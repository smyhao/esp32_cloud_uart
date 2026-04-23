import type { AddDeviceInput } from "../types/device";

const IPV4_SEGMENT = /^(25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)$/;

function isIPv4(host: string): boolean {
  const parts = host.split(".");
  if (parts.length !== 4) {
    return false;
  }
  return parts.every((part) => IPV4_SEGMENT.test(part));
}

export function parseAddDeviceInput(rawInput: string): AddDeviceInput {
  const text = rawInput.trim();
  if (!text) {
    throw new Error("请输入设备 IP 地址");
  }

  if (text.includes(":")) {
    const pieces = text.split(":");
    if (pieces.length !== 2) {
      throw new Error("仅支持 IPv4 或 IPv4:端口 格式");
    }
    const ip = pieces[0].trim();
    const portText = pieces[1].trim();
    if (!isIPv4(ip)) {
      throw new Error(`无效 IP 地址: ${ip}`);
    }
    if (!/^\d+$/.test(portText)) {
      throw new Error("端口必须是数字");
    }
    const udpPort = Number(portText);
    if (!Number.isInteger(udpPort) || udpPort < 1 || udpPort > 65535) {
      throw new Error("端口范围必须在 1-65535");
    }
    return { ip, udpPort };
  }

  if (!isIPv4(text)) {
    throw new Error(`无效 IP 地址: ${text}`);
  }
  return { ip: text };
}
