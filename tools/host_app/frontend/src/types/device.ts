export interface DeviceInfo {
  name: string;
  ip: string;
  version: string;
  tcp1Port: number;
  tcp2Port: number;
  udpPort: number;
  online: boolean;
}

export interface AddDeviceInput {
  ip: string;
  udpPort?: number;
}

export interface AuthSession {
  token: string;
  user: string;
  password: string;
  lastActiveAt: number;
}
