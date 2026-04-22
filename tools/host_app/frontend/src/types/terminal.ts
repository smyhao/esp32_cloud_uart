export interface TerminalDataEvent {
  deviceIP: string;
  rawHex: string;
  asciiText: string;
  at: string;
}

export interface TerminalLine {
  id: string;
  direction: "rx" | "tx" | "info" | "error";
  timestamp: string;
  asciiText: string;
  hexText: string;
}
