<script setup lang="ts">
import { computed, ref, watch } from "vue";
import type { DeviceInfo } from "../../types/device";
import { useDeviceStore } from "../../stores/device";
import { useSettingsStore } from "../../stores/settings";
import { backend } from "../../utils/backend";

const props = defineProps<{
  device: DeviceInfo | null;
}>();

const deviceStore = useDeviceStore();
const settingsStore = useSettingsStore();

const authUser = ref("admin");
const authPassword = ref("admin");
const loading = ref(false);
const saving = ref(false);
const rebooting = ref(false);
const configMap = ref<Record<string, string>>({});
const originalMap = ref<Record<string, string>>({});
const DEFAULT_UDP_PORT = 9090;

const categoryKeys: Record<string, string[]> = {
  WiFi: ["wifi_ssid", "wifi_password", "wifi_dhcp_enable", "wifi_static_ip", "wifi_gateway", "wifi_netmask"],
  Device: ["device_name", "admin_token", "admin_user", "admin_password"],
  UART1: ["uart1_baud", "uart1_data_bits", "uart1_stop_bits", "uart1_parity"],
  UART2: ["uart2_baud", "uart2_data_bits", "uart2_stop_bits", "uart2_parity"],
  Network: ["tcp_port_uart1", "tcp_port_uart2", "udp_port", "udp_discovery_enable", "target_ctrl_enable"],
  LED: ["status_led_enable", "status_led_gpio", "status_led_brightness", "status_led_order"]
};

const categoryDescriptions: Record<string, string> = {
  WiFi: "无线连接与静态地址设置",
  Device: "设备身份与管理员认证参数",
  UART1: "串口 1 数据帧参数",
  UART2: "串口 2 数据帧参数",
  Network: "TCP/UDP 通信端口与远控开关",
  LED: "状态灯开关、引脚与亮度配置"
};

const fieldLabels: Record<string, string> = {
  wifi_ssid: "WiFi SSID",
  wifi_password: "WiFi 密码",
  wifi_dhcp_enable: "DHCP 模式",
  wifi_static_ip: "静态 IP",
  wifi_gateway: "网关",
  wifi_netmask: "子网掩码",
  device_name: "设备名称",
  admin_token: "管理 Token",
  admin_user: "管理员账户",
  admin_password: "管理员密码",
  uart1_baud: "UART1 波特率",
  uart1_data_bits: "UART1 数据位",
  uart1_stop_bits: "UART1 停止位",
  uart1_parity: "UART1 校验",
  uart2_baud: "UART2 波特率",
  uart2_data_bits: "UART2 数据位",
  uart2_stop_bits: "UART2 停止位",
  uart2_parity: "UART2 校验",
  tcp_port_uart1: "TCP 端口 UART1",
  tcp_port_uart2: "TCP 端口 UART2",
  udp_port: "UDP 管理端口",
  udp_discovery_enable: "UDP 发现开关",
  target_ctrl_enable: "远程控制开关",
  status_led_enable: "状态灯开关",
  status_led_gpio: "状态灯 GPIO",
  status_led_brightness: "状态灯亮度",
  status_led_order: "灯珠颜色顺序"
};

const boolKeys = new Set(["wifi_dhcp_enable", "udp_discovery_enable", "target_ctrl_enable", "status_led_enable"]);
const passwordKeys = new Set(["wifi_password", "admin_password"]);
const numberKeys = new Set([
  "uart1_baud",
  "uart1_data_bits",
  "uart1_stop_bits",
  "uart1_parity",
  "uart2_baud",
  "uart2_data_bits",
  "uart2_stop_bits",
  "uart2_parity",
  "tcp_port_uart1",
  "tcp_port_uart2",
  "udp_port",
  "status_led_gpio",
  "status_led_brightness"
]);

const allKnownKeys = new Set(Object.values(categoryKeys).flat());

const aliasToCanonical: Record<string, string> = {
  dhcp: "wifi_dhcp_enable",
  wifi_dhcp: "wifi_dhcp_enable",
  wifi_dhcp_enable: "wifi_dhcp_enable",
  ip: "wifi_static_ip",
  wifi_ip: "wifi_static_ip",
  wifi_static_ip: "wifi_static_ip",
  gw: "wifi_gateway",
  wifi_gw: "wifi_gateway",
  wifi_gateway: "wifi_gateway",
  mask: "wifi_netmask",
  wifi_mask: "wifi_netmask",
  wifi_netmask: "wifi_netmask",
  tcp1: "tcp_port_uart1",
  tcp_port_uart1: "tcp_port_uart1",
  tcp2: "tcp_port_uart2",
  tcp_port_uart2: "tcp_port_uart2",
  udp: "udp_port",
  udp_port: "udp_port",
  udp_disc: "udp_discovery_enable",
  udp_discovery_enable: "udp_discovery_enable",
  target_ctrl: "target_ctrl_enable",
  target_ctrl_enable: "target_ctrl_enable",
  led_enable: "status_led_enable",
  status_led_enable: "status_led_enable",
  led_gpio: "status_led_gpio",
  status_led_gpio: "status_led_gpio",
  led_brightness: "status_led_brightness",
  status_led_brightness: "status_led_brightness",
  led_order: "status_led_order",
  status_led_order: "status_led_order"
};

const sections = computed(() =>
  Object.entries(categoryKeys).map(([name, keys]) => ({
    name,
    entries: keys.map((key) => ({
      key,
      value: configMap.value[key] ?? ""
    }))
  }))
);

const changedEntries = computed(() => {
  const result: Array<{ key: string; oldValue: string; newValue: string }> = [];
  const allKeys = new Set([...Object.keys(configMap.value), ...Object.keys(originalMap.value)]);
  for (const key of allKeys) {
    if (!allKnownKeys.has(key)) {
      continue;
    }
    const oldValue = originalMap.value[key] ?? "";
    const newValue = configMap.value[key] ?? "";
    if (oldValue !== newValue) {
      result.push({ key, oldValue, newValue });
    }
  }
  return result;
});

const writableChanges = computed(() => changedEntries.value);

watch(
  () => props.device?.ip,
  (deviceIP) => {
    configMap.value = {};
    originalMap.value = {};
    if (!deviceIP) {
      return;
    }
    const auth = settingsStore.settings.lastAuth[deviceIP];
    if (auth?.user) {
      authUser.value = auth.user;
    }
    if (auth?.password) {
      authPassword.value = auth.password;
    }
  },
  { immediate: true }
);

const normalizeBoolValue = (value: string): string => {
  const text = String(value ?? "").trim().toLowerCase();
  return text === "1" || text === "true" ? "true" : "false";
};

const normalizeConfigFromDevice = (data: Record<string, string>): Record<string, string> => {
  const normalized: Record<string, string> = {};
  for (const [rawKey, rawValue] of Object.entries(data)) {
    const canonicalKey = aliasToCanonical[rawKey] ?? rawKey;
    if (!allKnownKeys.has(canonicalKey)) {
      continue;
    }
    normalized[canonicalKey] = String(rawValue ?? "");
  }

  for (const key of allKnownKeys) {
    if (!(key in normalized)) {
      normalized[key] = "";
    }
  }
  for (const key of boolKeys) {
    normalized[key] = normalizeBoolValue(normalized[key]);
  }
  return normalized;
};

const outboundValue = (key: string, value: string): string => {
  if (boolKeys.has(key)) {
    return normalizeBoolValue(value) === "true" ? "1" : "0";
  }
  return value;
};

const fieldInputType = (key: string): "text" | "password" | "number" => {
  if (passwordKeys.has(key)) {
    return "password";
  }
  if (numberKeys.has(key)) {
    return "number";
  }
  return "text";
};

const setField = (key: string, value: string) => {
  configMap.value[key] = value;
};

const fieldDisplayName = (key: string): string => fieldLabels[key] ?? key;

const isFieldChanged = (key: string): boolean => (configMap.value[key] ?? "") !== (originalMap.value[key] ?? "");

const log = (action: string, status: "success" | "fail" | "info", message: string) => {
  settingsStore.appendOperationLog({
    deviceIP: props.device?.ip ?? "",
    category: "config",
    action,
    status,
    message
  });
  void settingsStore.save();
};

const normalizeUDPPort = (input: unknown): number => {
  const numeric = Number(input);
  if (!Number.isInteger(numeric) || numeric < 1 || numeric > 65535) {
    return DEFAULT_UDP_PORT;
  }
  return numeric;
};

const resolveDeviceUDPPort = (device: DeviceInfo | null): number => {
  if (!device) {
    return DEFAULT_UDP_PORT;
  }
  return normalizeUDPPort(device.udpPort);
};

const ensureAuthContext = async () => {
  const device = props.device;
  if (!device) {
    throw new Error("Please select a device first.");
  }
  if (!authUser.value.trim() || !authPassword.value.trim()) {
    throw new Error("Please input admin user and password.");
  }
  settingsStore.setLastAuth(device.ip, authUser.value.trim(), authPassword.value);
  await settingsStore.save();
};

const loadConfig = async () => {
  const device = props.device;
  if (!device) {
    return;
  }
  const currentUdpPort = resolveDeviceUDPPort(device);
  loading.value = true;
  try {
    await ensureAuthContext();
    const data = await deviceStore.withDeviceToken({
      deviceIP: device.ip,
      udpPort: currentUdpPort,
      user: authUser.value.trim(),
      password: authPassword.value.trim(),
      action: (token) => backend.getConfig(device.ip, currentUdpPort, token)
    });

    const normalized = normalizeConfigFromDevice(data);
    configMap.value = { ...normalized };
    originalMap.value = { ...normalized };
    const loadedUdpPort = normalizeUDPPort(normalized.udp_port);
    deviceStore.updateDeviceUdpPort(device.ip, loadedUdpPort);
    log("load", "success", "Remote config loaded.");
  } catch (error) {
    log("load", "fail", `Load config failed: ${String(error)}`);
    window.alert(String(error));
  } finally {
    loading.value = false;
  }
};

const saveChanges = async () => {
  const device = props.device;
  if (!device) {
    return;
  }
  if (writableChanges.value.length === 0) {
    window.alert("No writable changes.");
    return;
  }

  const diffPreview = writableChanges.value
    .slice(0, 8)
    .map((item) => `${item.key}: ${item.oldValue} -> ${item.newValue}`)
    .join("\n");
  const confirmed = window.confirm(
    `Save ${writableChanges.value.length} changes?\n\n${diffPreview}${writableChanges.value.length > 8 ? "\n..." : ""}`
  );
  if (!confirmed) {
    return;
  }

  saving.value = true;
  try {
    await ensureAuthContext();
    const baseUdpPort = resolveDeviceUDPPort(device);
    const udpPortChange = writableChanges.value.find((item) => item.key === "udp_port");
    await deviceStore.withDeviceToken({
      deviceIP: device.ip,
      udpPort: baseUdpPort,
      user: authUser.value.trim(),
      password: authPassword.value.trim(),
      action: async (token) => {
        let activeUdpPort = baseUdpPort;
        for (const item of writableChanges.value.filter((entry) => entry.key !== "udp_port")) {
          await backend.setConfig(device.ip, activeUdpPort, token, item.key, outboundValue(item.key, item.newValue));
        }
        if (udpPortChange) {
          await backend.setConfig(
            device.ip,
            activeUdpPort,
            token,
            udpPortChange.key,
            outboundValue(udpPortChange.key, udpPortChange.newValue)
          );
          activeUdpPort = normalizeUDPPort(udpPortChange.newValue);
        }
        await backend.saveConfig(device.ip, activeUdpPort, token);
      }
    });

    originalMap.value = { ...configMap.value };
    if (udpPortChange) {
      deviceStore.updateDeviceUdpPort(device.ip, normalizeUDPPort(udpPortChange.newValue));
    }
    log("save", "success", `Saved ${writableChanges.value.length} items.`);
  } catch (error) {
    log("save", "fail", `Save config failed: ${String(error)}`);
    window.alert(String(error));
  } finally {
    saving.value = false;
  }
};

const rebootDevice = async () => {
  const device = props.device;
  if (!device) {
    return;
  }
  const currentUdpPort = resolveDeviceUDPPort(device);
  const ok = window.confirm("Reboot device now?");
  if (!ok) {
    return;
  }
  rebooting.value = true;
  try {
    await ensureAuthContext();
    await deviceStore.withDeviceToken({
      deviceIP: device.ip,
      udpPort: currentUdpPort,
      user: authUser.value.trim(),
      password: authPassword.value.trim(),
      action: (token) => backend.rebootDevice(device.ip, currentUdpPort, token)
    });
    log("reboot", "success", "Reboot command sent.");
  } catch (error) {
    log("reboot", "fail", `Reboot failed: ${String(error)}`);
    window.alert(String(error));
  } finally {
    rebooting.value = false;
  }
};
</script>

<template>
  <section class="config-view">
    <header class="top-row">
      <div class="device-meta">
        <strong>{{ device?.name || "未选择设备" }}</strong>
        <span>{{ device?.ip || "N/A" }}</span>
        <em>UDP {{ resolveDeviceUDPPort(device) }}</em>
      </div>
      <div class="auth">
        <input v-model="authUser" type="text" placeholder="admin user" />
        <input v-model="authPassword" type="password" placeholder="admin password" />
      </div>
      <div class="actions">
        <button type="button" :disabled="loading || !device" @click="loadConfig">Load</button>
        <button type="button" class="warn" :disabled="saving || !device" @click="saveChanges">Save</button>
        <button type="button" class="danger" :disabled="rebooting || !device" @click="rebootDevice">Reboot</button>
      </div>
    </header>

    <main class="form-content">
      <article v-for="section in sections" :key="section.name" class="section">
        <header class="section-head">
          <h3>{{ section.name }}</h3>
          <p>{{ categoryDescriptions[section.name] }}</p>
        </header>
        <div class="field-grid">
          <label v-for="item in section.entries" :key="item.key" class="field" :class="{ changed: isFieldChanged(item.key) }">
            <span class="field-label">{{ fieldDisplayName(item.key) }}</span>
            <span class="field-key">{{ item.key }}</span>
            <select
              v-if="boolKeys.has(item.key)"
              :value="item.value || 'false'"
              @change="setField(item.key, ($event.target as HTMLSelectElement).value)"
            >
              <option value="true">true</option>
              <option value="false">false</option>
            </select>
            <input
              v-else
              :type="fieldInputType(item.key)"
              :value="item.value"
              @input="setField(item.key, ($event.target as HTMLInputElement).value)"
            />
          </label>
        </div>
      </article>
    </main>

    <footer class="diff-bar">
      <strong>Changes: {{ changedEntries.length }}</strong>
      <span>Writable: {{ writableChanges.length }}</span>
      <span>修改 UDP 端口后会自动切换后续请求端口</span>
    </footer>
  </section>
</template>

<style scoped>
.config-view {
  display: grid;
  gap: 12px;
  min-height: 0;
  animation: tab-fade 220ms ease;
}

.top-row {
  display: grid;
  grid-template-columns: minmax(170px, 210px) minmax(220px, 1fr) auto;
  gap: 10px;
  align-items: center;
  border: 1px solid color-mix(in oklab, var(--line-soft) 72%, transparent);
  border-radius: var(--radius-md);
  background: linear-gradient(170deg, color-mix(in oklab, var(--panel-raised) 85%, transparent), var(--panel));
  padding: 10px 12px;
  box-shadow: var(--shadow-soft);
}

.device-meta {
  display: grid;
  gap: 3px;
  align-content: center;
}

.device-meta strong {
  font-size: 13px;
}

.device-meta span {
  font-size: 11px;
  color: var(--text-dim);
}

.device-meta em {
  width: fit-content;
  font-style: normal;
  font-size: 11px;
  color: var(--accent);
  border: 1px solid color-mix(in oklab, var(--accent) 52%, transparent);
  border-radius: 999px;
  padding: 2px 8px;
}

.auth {
  display: grid;
  grid-template-columns: repeat(2, minmax(130px, 1fr));
  gap: 8px;
}

.actions {
  display: flex;
  gap: 8px;
}

button,
input,
select {
  border: 1px solid color-mix(in oklab, var(--line-soft) 80%, transparent);
  border-radius: var(--radius-sm);
  background: color-mix(in oklab, var(--bg-muted) 88%, transparent);
  color: var(--text-main);
  padding: 8px 10px;
  font-size: 12px;
}

button {
  cursor: pointer;
  font-weight: 600;
  background: linear-gradient(180deg, color-mix(in oklab, var(--panel-raised) 78%, transparent), transparent);
}

button.warn {
  border-color: color-mix(in oklab, var(--warn) 58%, var(--line-soft));
  color: var(--warn);
}

button.danger {
  border-color: color-mix(in oklab, var(--danger) 58%, var(--line-soft));
  color: var(--danger);
}

.form-content {
  overflow: auto;
  display: grid;
  gap: 12px;
  padding-right: 2px;
}

.section {
  border: 1px solid color-mix(in oklab, var(--line-soft) 72%, transparent);
  border-radius: var(--radius-md);
  background:
    linear-gradient(165deg, color-mix(in oklab, var(--panel-raised) 84%, transparent), var(--panel));
  padding: 12px;
  box-shadow: var(--shadow-soft);
}

.section-head {
  margin-bottom: 10px;
}

.section h3 {
  margin: 0;
  font-size: 13px;
  color: color-mix(in oklab, var(--accent) 90%, #ffffff 3%);
}

.section p {
  margin: 3px 0 0;
  color: var(--text-dim);
  font-size: 11px;
}

.field-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(240px, 1fr));
  gap: 9px;
}

.field {
  display: grid;
  gap: 4px;
  border: 1px solid color-mix(in oklab, var(--line-soft) 68%, transparent);
  border-radius: var(--radius-sm);
  background: color-mix(in oklab, var(--bg-muted) 60%, transparent);
  padding: 8px;
}

.field.changed {
  border-color: color-mix(in oklab, var(--accent) 60%, var(--line-soft));
  box-shadow: inset 0 0 0 1px color-mix(in oklab, var(--accent) 12%, transparent);
}

.field-label {
  color: var(--text-main);
  font-size: 12px;
  font-weight: 600;
}

.field-key {
  color: var(--text-dim);
  font-size: 11px;
}

.diff-bar {
  border: 1px solid color-mix(in oklab, var(--line-soft) 72%, transparent);
  border-radius: var(--radius-md);
  background: linear-gradient(180deg, color-mix(in oklab, var(--panel) 92%, #ffffff 3%), var(--panel-2));
  padding: 8px 12px;
  display: flex;
  flex-wrap: wrap;
  gap: 10px;
  align-items: center;
  font-size: 12px;
  color: var(--text-muted);
}

.diff-bar strong {
  color: var(--accent);
}

@media (max-width: 1100px) {
  .top-row {
    grid-template-columns: 1fr;
  }

  .auth {
    grid-template-columns: 1fr;
  }
}

@keyframes tab-fade {
  from {
    opacity: 0.3;
    transform: translateY(6px);
  }
  to {
    opacity: 1;
    transform: translateY(0);
  }
}
</style>
