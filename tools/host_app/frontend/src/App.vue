<script setup lang="ts">
import { computed, onMounted, ref, watch } from "vue";
import AppHeader from "./components/layout/AppHeader.vue";
import AppSidebar from "./components/layout/AppSidebar.vue";
import AppMain from "./components/layout/AppMain.vue";
import type { AddDeviceInput } from "./types/device";
import { useDeviceStore } from "./stores/device";
import { useSettingsStore } from "./stores/settings";

const deviceStore = useDeviceStore();
const settingsStore = useSettingsStore();

const activeTab = ref<"discovery" | "terminal" | "config" | "ota">("discovery");
const tcpConnected = ref(false);
const lastAction = ref("Ready");

const selectedDevice = computed(() => deviceStore.selectedDevice);
const udpAuthenticated = computed(() => {
  const deviceIP = selectedDevice.value?.ip;
  if (!deviceIP) {
    return false;
  }
  return Boolean(deviceStore.authState[deviceIP]?.token);
});

const selectDevice = (deviceIP: string) => {
  deviceStore.selectDevice(deviceIP);
};

const scanDevices = async () => {
  try {
    await deviceStore.scanDevices();
    lastAction.value = `扫描完成，共 ${deviceStore.devices.length} 台设备`;
  } catch (error) {
    lastAction.value = `扫描失败: ${String(error)}`;
  }
};

const addDevice = async (input: AddDeviceInput) => {
  try {
    await deviceStore.addDevice(input);
    lastAction.value =
      input.udpPort && input.udpPort !== 9090
        ? `已添加设备 ${input.ip}:${input.udpPort}`
        : `已添加设备 ${input.ip}`;
  } catch (error) {
    lastAction.value = `添加失败: ${String(error)}`;
  }
};

const switchTab = (tab: "discovery" | "terminal" | "config" | "ota") => {
  if (!selectedDevice.value && tab !== "discovery") {
    activeTab.value = "discovery";
    lastAction.value = "请先选择设备";
    return;
  }
  activeTab.value = tab;
};

const openTabWithDevice = (payload: { tab: "terminal" | "config" | "ota"; deviceIP: string }) => {
  deviceStore.selectDevice(payload.deviceIP);
  activeTab.value = payload.tab;
};

watch(
  () => selectedDevice.value,
  (device) => {
    if (!device) {
      return;
    }
    settingsStore.upsertSavedDevice({
      name: device.name || "Unnamed Device",
      ip: device.ip,
      udpPort: device.udpPort
    });
    void settingsStore.save();
  }
);

onMounted(async () => {
  try {
    await settingsStore.load();
  } catch (error) {
    lastAction.value = `本地设置加载失败: ${String(error)}`;
  }

  for (const item of settingsStore.settings.savedDevices) {
    deviceStore.upsertDevice({
      name: item.name,
      ip: item.ip,
      version: "",
      tcp1Port: 8081,
      tcp2Port: 8082,
      udpPort: item.udpPort ?? 9090,
      online: false
    });
  }
  if (deviceStore.devices.length > 0) {
    deviceStore.selectDevice(deviceStore.devices[0].ip);
  }
  await scanDevices();
});
</script>

<template>
  <div class="app-shell">
    <AppHeader
      :active-tab="activeTab"
      :selected-device="selectedDevice"
      :tcp-connected="tcpConnected"
      :udp-authenticated="udpAuthenticated"
      @switch-tab="switchTab"
    />

    <div class="body">
      <AppSidebar
        :devices="deviceStore.devices"
        :selected-device-ip="deviceStore.selectedDeviceIP"
        :scan-loading="deviceStore.scanLoading"
        @scan="scanDevices"
        @select-device="selectDevice"
        @add-device="addDevice"
        @open-tab="openTabWithDevice"
      />

      <AppMain
        :active-tab="activeTab"
        :devices="deviceStore.devices"
        :selected-device="selectedDevice"
        :selected-device-ip="deviceStore.selectedDeviceIP"
        :scan-loading="deviceStore.scanLoading"
        @scan="scanDevices"
        @select-device="selectDevice"
        @open-tab="openTabWithDevice"
        @add-device="addDevice"
        @connection-changed="(v) => (tcpConnected = v)"
      />
    </div>

    <footer class="status-bar">
      <span>Device: {{ selectedDevice?.name || "-" }}</span>
      <span>IP: {{ selectedDevice?.ip || "-" }}</span>
      <span>UDP: {{ selectedDevice?.udpPort || 9090 }}</span>
      <span>TCP: {{ tcpConnected ? "Connected" : "Disconnected" }}</span>
      <span>UDP Auth: {{ udpAuthenticated ? "Authenticated" : "Not Authenticated" }}</span>
      <span class="action">{{ lastAction }}</span>
      <span>{{ new Date().toLocaleTimeString("zh-CN", { hour12: false }) }}</span>
    </footer>
  </div>
</template>

<style scoped>
.app-shell {
  min-height: 100vh;
  display: grid;
  grid-template-rows: auto 1fr auto;
  background:
    linear-gradient(180deg, rgba(255, 255, 255, 0.01), transparent 30%);
}

.body {
  min-height: 0;
  display: grid;
  grid-template-columns: 320px 1fr;
  overflow: hidden;
}

.status-bar {
  display: flex;
  flex-wrap: wrap;
  gap: 10px;
  align-items: center;
  border-top: 1px solid var(--line-soft);
  background: linear-gradient(180deg, color-mix(in oklab, var(--panel-2) 90%, #000 6%), var(--panel-2));
  padding: 9px 12px;
  font-size: 12px;
  color: var(--text-dim);
  letter-spacing: 0.2px;
}

.status-bar .action {
  color: var(--accent);
  font-weight: 600;
}

@media (max-width: 1080px) {
  .body {
    grid-template-columns: 1fr;
    grid-template-rows: auto 1fr;
  }
}
</style>
