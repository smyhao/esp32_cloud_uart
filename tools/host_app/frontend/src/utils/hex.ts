export function hexToBytes(input: string): Uint8Array {
  const normalized = input.replace(/\s+/g, "").toLowerCase();
  if (!normalized) {
    return new Uint8Array();
  }
  if (!/^[0-9a-f]+$/.test(normalized)) {
    throw new Error("HEX 内容包含非法字符");
  }
  if (normalized.length % 2 !== 0) {
    throw new Error("HEX 字符长度必须是偶数");
  }

  const bytes = new Uint8Array(normalized.length / 2);
  for (let i = 0; i < normalized.length; i += 2) {
    bytes[i / 2] = Number.parseInt(normalized.slice(i, i + 2), 16);
  }
  return bytes;
}

export function bytesToHex(data: Uint8Array): string {
  return Array.from(data)
    .map((v) => v.toString(16).padStart(2, "0"))
    .join(" ")
    .toUpperCase();
}

export function textToBytes(text: string): Uint8Array {
  return new TextEncoder().encode(text);
}
