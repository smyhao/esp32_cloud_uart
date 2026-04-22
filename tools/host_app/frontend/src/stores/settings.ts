import { defineStore } from "pinia";
import type {
  AppSettings,
  DeviceScopedTerminalSettings,
  OperationLogEntry,
  QuickCommand,
  SavedDevice
} from "../types/config";
import { backend } from "../utils/backend";

function defaultSettings(): AppSettings {
  return {
    savedDevices: [],
    lastAuth: {},
    quickCommands: [],
    deviceTerminalSettings: [],
    operationLogs: []
  };
}

function nowISO(): string {
  return new Date().toISOString();
}

function id(prefix: string): string {
  return `${prefix}-${Date.now()}-${Math.random().toString(16).slice(2, 8)}`;
}

export const useSettingsStore = defineStore("settings", {
  state: () => ({
    settings: defaultSettings() as AppSettings,
    loaded: false,
    loading: false,
    saving: false
  }),
  getters: {
    quickCommands(state): QuickCommand[] {
      return state.settings.quickCommands;
    },
    operationLogs(state): OperationLogEntry[] {
      return state.settings.operationLogs;
    }
  },
  actions: {
    async load() {
      if (this.loading) {
        return;
      }
      this.loading = true;
      try {
        this.settings = await backend.loadSettings();
        this.loaded = true;
      } catch (error) {
        if (!this.loaded) {
          this.settings = defaultSettings();
          this.loaded = true;
        }
        throw error;
      } finally {
        this.loading = false;
      }
    },
    async save() {
      this.saving = true;
      try {
        await backend.saveSettings(this.settings);
      } finally {
        this.saving = false;
      }
    },
    upsertSavedDevice(device: SavedDevice) {
      const index = this.settings.savedDevices.findIndex((item) => item.ip === device.ip);
      if (index === -1) {
        this.settings.savedDevices.unshift(device);
        return;
      }
      this.settings.savedDevices[index] = device;
    },
    setLastAuth(deviceIP: string, user: string, password: string) {
      this.settings.lastAuth[deviceIP] = { user, password };
    },
    upsertTerminalSettings(item: DeviceScopedTerminalSettings) {
      const index = this.settings.deviceTerminalSettings.findIndex((v) => v.deviceIP === item.deviceIP);
      if (index === -1) {
        this.settings.deviceTerminalSettings.push(item);
        return;
      }
      this.settings.deviceTerminalSettings[index] = item;
    },
    getTerminalSettings(deviceIP: string): DeviceScopedTerminalSettings {
      return (
        this.settings.deviceTerminalSettings.find((item) => item.deviceIP === deviceIP) ?? {
          deviceIP,
          preferredUART: "uart1",
          displayMode: "ascii",
          appendNewline: true,
          autoReconnect: false
        }
      );
    },
    addQuickCommand(input?: Partial<QuickCommand>): QuickCommand {
      const command: QuickCommand = {
        id: id("cmd"),
        name: input?.name ?? "New Command",
        content: input?.content ?? "",
        mode: input?.mode ?? "text",
        appendNewline: input?.appendNewline ?? false,
        confirmBeforeSend: input?.confirmBeforeSend ?? false,
        hotkey: input?.hotkey,
        deviceIP: input?.deviceIP
      };
      this.settings.quickCommands.push(command);
      return command;
    },
    updateQuickCommand(command: QuickCommand) {
      const index = this.settings.quickCommands.findIndex((item) => item.id === command.id);
      if (index === -1) {
        this.settings.quickCommands.push(command);
        return;
      }
      this.settings.quickCommands[index] = command;
    },
    removeQuickCommand(commandID: string) {
      this.settings.quickCommands = this.settings.quickCommands.filter((item) => item.id !== commandID);
    },
    appendOperationLog(entry: Omit<OperationLogEntry, "id" | "createdAt">) {
      this.settings.operationLogs.unshift({
        id: id("log"),
        createdAt: nowISO(),
        ...entry
      });
      if (this.settings.operationLogs.length > 500) {
        this.settings.operationLogs = this.settings.operationLogs.slice(0, 500);
      }
    }
  }
});
