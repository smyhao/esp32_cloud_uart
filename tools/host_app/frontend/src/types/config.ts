export interface SavedDevice {
  name: string;
  ip: string;
  udpPort?: number;
}

export interface AuthInfo {
  user: string;
  password: string;
}

export interface QuickCommand {
  id: string;
  name: string;
  content: string;
  mode: "text" | "hex";
  appendNewline: boolean;
  confirmBeforeSend: boolean;
  hotkey?: string;
  deviceIP?: string;
}

export interface DeviceScopedTerminalSettings {
  deviceIP: string;
  preferredUART: "uart1" | "uart2";
  displayMode: "ascii" | "hex";
  appendNewline: boolean;
  autoReconnect: boolean;
}

export interface OperationLogEntry {
  id: string;
  deviceIP: string;
  category: "terminal" | "auth" | "config" | "ota" | "system";
  action: string;
  status: "success" | "fail" | "info";
  message: string;
  createdAt: string;
}

export interface AppSettings {
  savedDevices: SavedDevice[];
  lastAuth: Record<string, AuthInfo>;
  quickCommands: QuickCommand[];
  deviceTerminalSettings: DeviceScopedTerminalSettings[];
  operationLogs: OperationLogEntry[];
}
