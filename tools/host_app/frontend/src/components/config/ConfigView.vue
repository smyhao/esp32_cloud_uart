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

const categoryKeys: Record<string, string[]> = {
  WiFi: ["wifi_ssid", "wifi_password", "wifi_dhcp_enable", "wifi_static_ip", "wifi_gateway", "wifi_netmask"],
  Device: ["device_name", "admin_token", "admin_user", "admin_password"],
  UART1: ["uart1_baud", "uart1_data_bits", "uart1_stop_bits", "uart1_parity"],
  UART2: ["uart2_baud", "uart2_data_bits", "uart2_stop_bits", "uart2_parity"],
  Network: ["tcp_port_uart1", "tcp_port_uart2", "udp_port", "udp_discovery_enable", "target_ctrl_enable"],
  LED: ["status_led_enable", "status_led_gpio", "status_led_brightness", "status_led_order"]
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
  loading.value = true;
  try {
    await ensureAuthContext();
    const data = await deviceStore.withDeviceToken({
      deviceIP: device.ip,
      udpPort: 9090,
      user: authUser.value.trim(),
      password: authPassword.value.trim(),
      action: (token) => backend.getConfig(device.ip, 9090, token)
    });

    const normalized = normalizeConfigFromDevice(data);
    configMap.value = { ...normalized };
    originalMap.value = { ...normalized };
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
    await deviceStore.withDeviceToken({
      deviceIP: device.ip,
      udpPort: 9090,
      user: authUser.value.trim(),
      password: authPassword.value.trim(),
      action: async (token) => {
        for (const item of writableChanges.value) {
          await backend.setConfig(device.ip, 9090, token, item.key, outboundValue(item.key, item.newValue));
        }
        await backend.saveConfig(device.ip, 9090, token);
      }
    });

    originalMap.value = { ...configMap.value };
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
  const ok = window.confirm("Reboot device now?");
  if (!ok) {
    return;
  }
  rebooting.value = true;
  try {
    await ensureAuthContext();
    await deviceStore.withDeviceToken({
      deviceIP: device.ip,
      udpPort: 9090,
      user: authUser.value.trim(),
      password: authPassword.value.trim(),
      action: (token) => backend.rebootDevice(device.ip, 9090, token)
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
        <h3>{{ section.name }}</h3>
        <div class="field-grid">
          <label v-for="item in section.entries" :key="item.key" class="field">
            <span>{{ item.key }}</span>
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
    </footer>
  </section>
</template>

<style scoped>
.config-view {
  display: grid;
  gap: 12px;
  min-height: 0;
}

.top-row {
  display: flex;
  gap: 12px;
  align-items: center;
  justify-content: space-between;
  border: 1px solid var(--line-soft);
  border-radius: 10px;
  background: var(--panel);
  padding: 10px;
}

.auth {
  display: grid;
  grid-template-columns: 140px 180px;
  gap: 8px;
}

.actions {
  display: flex;
  gap: 8px;
}

button,
input,
select {
  border: 1px solid var(--line-soft);
  border-radius: 8px;
  background: var(--bg-muted);
  color: var(--text-main);
  padding: 7px 10px;
  font-size: 12px;
}

button {
  cursor: pointer;
}

button.warn {
  border-color: color-mix(in oklab, var(--warn) 60%, var(--line-soft));
  color: var(--warn);
}

button.danger {
  border-color: color-mix(in oklab, var(--danger) 60%, var(--line-soft));
  color: var(--danger);
}

.form-content {
  overflow: auto;
  display: grid;
  gap: 10px;
}

.section {
  border: 1px solid var(--line-soft);
  border-radius: 10px;
  background: var(--panel);
  padding: 10px;
}

.section h3 {
  margin: 0 0 10px;
  font-size: 13px;
  color: var(--accent);
}

.field-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(240px, 1fr));
  gap: 8px;
}

.field {
  display: grid;
  gap: 4px;
}

.field span {
  color: var(--text-muted);
  font-size: 11px;
}

.diff-bar {
  border: 1px solid var(--line-soft);
  border-radius: 10px;
  background: var(--panel);
  padding: 8px 10px;
  display: flex;
  gap: 12px;
  align-items: center;
  font-size: 12px;
}

@media (max-width: 1100px) {
  .top-row {
    flex-direction: column;
    align-items: stretch;
  }

  .auth {
    grid-template-columns: 1fr;
  }
}
</style>
