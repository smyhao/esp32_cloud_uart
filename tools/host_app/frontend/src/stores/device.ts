import { defineStore } from "pinia";
import type { DeviceInfo, AuthSession } from "../types/device";
import { backend } from "../utils/backend";

interface WithTokenParams<T> {
  deviceIP: string;
  udpPort?: number;
  user?: string;
  password?: string;
  action: (token: string) => Promise<T>;
}

const queues = new Map<string, Promise<unknown>>();

function enqueueByDevice<T>(deviceIP: string, task: () => Promise<T>): Promise<T> {
  const previous = queues.get(deviceIP) ?? Promise.resolve();
  const current = previous.catch(() => undefined).then(task);
  queues.set(
    deviceIP,
    current.finally(() => {
      if (queues.get(deviceIP) === current) {
        queues.delete(deviceIP);
      }
    })
  );
  return current;
}

function normalizeError(error: unknown): string {
  if (error instanceof Error) {
    return error.message;
  }
  if (typeof error === "string") {
    return error;
  }
  return "未知错误";
}

function looksLikeTokenError(error: unknown): boolean {
  const text = normalizeError(error).toLowerCase();
  return (
    text.includes("auth") ||
    text.includes("token") ||
    text.includes("expired") ||
    text.includes("invalid") ||
    text.includes("认证")
  );
}

export const useDeviceStore = defineStore("device", {
  state: () => ({
    devices: [] as DeviceInfo[],
    selectedDeviceIP: "" as string,
    authState: {} as Record<string, AuthSession>,
    scanLoading: false,
    lastScanAt: 0
  }),
  getters: {
    selectedDevice(state): DeviceInfo | null {
      if (!state.selectedDeviceIP) {
        return null;
      }
      return state.devices.find((item) => item.ip === state.selectedDeviceIP) ?? null;
    },
    isAuthenticated: (state) => (deviceIP: string) => Boolean(state.authState[deviceIP]?.token)
  },
  actions: {
    upsertDevice(device: DeviceInfo) {
      const index = this.devices.findIndex((item) => item.ip === device.ip);
      if (index === -1) {
        this.devices.unshift(device);
        return;
      }
      this.devices[index] = device;
    },
    selectDevice(deviceIP: string) {
      this.selectedDeviceIP = deviceIP;
    },
    async scanDevices(timeoutMs = 1800) {
      this.scanLoading = true;
      try {
        const items = await backend.scanDevices(timeoutMs);
        this.devices = items.sort((a, b) => a.ip.localeCompare(b.ip));
        if (!this.selectedDeviceIP && this.devices.length > 0) {
          this.selectedDeviceIP = this.devices[0].ip;
        }
        this.lastScanAt = Date.now();
      } finally {
        this.scanLoading = false;
      }
    },
    async addDevice(ip: string) {
      const device = await backend.addDevice(ip);
      if (device) {
        this.upsertDevice(device);
        this.selectedDeviceIP = device.ip;
      }
      return device;
    },
    clearAuth(deviceIP: string) {
      delete this.authState[deviceIP];
    },
    async ensureAuth(deviceIP: string, udpPort: number, user: string, password: string): Promise<string> {
      const token = await backend.authDevice(deviceIP, udpPort, user, password);
      this.authState[deviceIP] = {
        token,
        user,
        password,
        lastActiveAt: Date.now()
      };
      return token;
    },
    async withDeviceToken<T>(params: WithTokenParams<T>): Promise<T> {
      return enqueueByDevice(params.deviceIP, async () => {
        const udpPort = params.udpPort ?? 9090;
        let session = this.authState[params.deviceIP];

        const user = params.user ?? session?.user;
        const password = params.password ?? session?.password;
        if (!session?.token) {
          if (!user || !password) {
            throw new Error("设备尚未认证，请输入账号密码");
          }
          const token = await this.ensureAuth(params.deviceIP, udpPort, user, password);
          session = this.authState[params.deviceIP];
          session.token = token;
        }

        try {
          const result = await params.action(session.token);
          session.lastActiveAt = Date.now();
          return result;
        } catch (error) {
          if (!looksLikeTokenError(error)) {
            throw error;
          }
          if (!user || !password) {
            throw error;
          }
          const token = await this.ensureAuth(params.deviceIP, udpPort, user, password);
          const result = await params.action(token);
          this.authState[params.deviceIP].lastActiveAt = Date.now();
          return result;
        }
      });
    }
  }
});
