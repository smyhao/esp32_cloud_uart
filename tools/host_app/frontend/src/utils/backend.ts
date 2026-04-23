import { Call, Events } from "@wailsio/runtime";
import type { AppSettings } from "../types/config";
import type { AddDeviceInput, DeviceInfo } from "../types/device";
import type { TerminalDataEvent } from "../types/terminal";

const unavailableError = () => new Error("Wails 后端未连接，请用 Wails 桌面模式运行");

async function call<T>(methodName: string, ...args: unknown[]): Promise<T> {
  try {
    return (await Call.ByName(methodName, ...args)) as T;
  } catch (error) {
    const text = String(error ?? "");
    if (text.includes("transport") || text.includes("not initialized")) {
      throw unavailableError();
    }
    throw error;
  }
}

async function callAppMethod<T>(method: string, ...args: unknown[]): Promise<T> {
  const candidates = [`main.App.${method}`, `App.${method}`, `cloud_uart_manager.App.${method}`];
  let lastError: unknown = new Error("no backend method candidates");
  for (const name of candidates) {
    try {
      return await call<T>(name, ...args);
    } catch (error) {
      const text = String(error ?? "");
      const missingMethod =
        text.includes("unknown bound method name") ||
        text.includes("unknown method") ||
        text.includes("method not found") ||
        text.includes("ReferenceError");
      if (!missingMethod) {
        throw error;
      }
      lastError = error;
    }
  }
  throw lastError;
}

function toPayload<T>(event: unknown): T {
  if (event && typeof event === "object" && "data" in (event as Record<string, unknown>)) {
    return (event as { data: T }).data;
  }
  if (event === undefined) {
    throw unavailableError();
  }
  return event as T;
}

export const backend = {
  scanDevices(timeoutMs = 1500) {
    return callAppMethod<DeviceInfo[]>("ScanDevices", timeoutMs);
  },
  addDevice(input: AddDeviceInput) {
    return callAppMethod<DeviceInfo | null>("AddDevice", input.ip, input.udpPort ?? 0);
  },
  authDevice(deviceIP: string, udpPort: number, user: string, pass: string) {
    return callAppMethod<string>("AuthDevice", deviceIP, udpPort, user, pass);
  },
  getConfig(deviceIP: string, udpPort: number, token: string) {
    return callAppMethod<Record<string, string>>("GetConfig", deviceIP, udpPort, token);
  },
  setConfig(deviceIP: string, udpPort: number, token: string, key: string, value: string) {
    return callAppMethod<void>("SetConfig", deviceIP, udpPort, token, key, value);
  },
  saveConfig(deviceIP: string, udpPort: number, token: string) {
    return callAppMethod<void>("SaveConfig", deviceIP, udpPort, token);
  },
  rebootDevice(deviceIP: string, udpPort: number, token: string) {
    return callAppMethod<void>("RebootDevice", deviceIP, udpPort, token);
  },
  triggerOTA(deviceIP: string, udpPort: number, token: string, url: string) {
    return callAppMethod<void>("TriggerOTA", deviceIP, udpPort, token, url);
  },
  connectTerminal(deviceIP: string, port: number) {
    return callAppMethod<void>("ConnectTerminal", deviceIP, port);
  },
  disconnectTerminal() {
    return callAppMethod<void>("DisconnectTerminal");
  },
  sendData(data: Uint8Array) {
    return callAppMethod<void>("SendData", Array.from(data));
  },
  loadSettings() {
    return callAppMethod<AppSettings>("LoadSettings");
  },
  saveSettings(settings: AppSettings) {
    return callAppMethod<void>("SaveSettings", settings);
  }
};

export function onTerminalData(handler: (payload: TerminalDataEvent) => void): () => void {
  const callback = (event: unknown) => {
    handler(toPayload<TerminalDataEvent>(event));
  };
  return Events.On("terminal:data", callback);
}

export function onTerminalDisconnect(handler: (payload: { deviceIP: string; error: string }) => void): () => void {
  const callback = (event: unknown) => {
    handler(toPayload<{ deviceIP: string; error: string }>(event));
  };
  return Events.On("terminal:disconnected", callback);
}
