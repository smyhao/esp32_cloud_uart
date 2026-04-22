<script setup lang="ts">
import { ref } from "vue";
import type { DeviceInfo } from "../../types/device";
import DeviceList from "../discovery/DeviceList.vue";
import ScanButton from "../discovery/ScanButton.vue";
import TerminalView from "../terminal/TerminalView.vue";
import ConfigView from "../config/ConfigView.vue";
import OtaView from "../ota/OtaView.vue";

defineProps<{
  activeTab: "discovery" | "terminal" | "config" | "ota";
  devices: DeviceInfo[];
  selectedDevice: DeviceInfo | null;
  selectedDeviceIp: string;
  scanLoading: boolean;
}>();

const emit = defineEmits<{
  (e: "scan"): void;
  (e: "select-device", ip: string): void;
  (e: "open-tab", payload: { tab: "terminal" | "config" | "ota"; deviceIP: string }): void;
  (e: "connection-changed", value: boolean): void;
  (e: "add-device", ip: string): void;
}>();

const addIP = ref("");

const submitAddDevice = () => {
  const ip = addIP.value.trim();
  if (!ip) {
    return;
  }
  emit("add-device", ip);
  addIP.value = "";
};
</script>

<template>
  <section class="main-area">
    <div v-if="activeTab === 'discovery'" class="discovery-tab">
      <header class="tab-toolbar">
        <ScanButton :loading="scanLoading" @scan="emit('scan')" />
        <div class="manual-add">
          <input v-model="addIP" type="text" placeholder="手动添加设备 IP" @keydown.enter="submitAddDevice" />
          <button type="button" @click="submitAddDevice">添加</button>
        </div>
      </header>
      <DeviceList
        :devices="devices"
        :selected-device-ip="selectedDeviceIp"
        @select="(ip) => emit('select-device', ip)"
        @open-tab="(payload) => emit('open-tab', payload)"
      />
    </div>

    <TerminalView
      v-else-if="activeTab === 'terminal'"
      :device="selectedDevice"
      @connection-changed="(v) => emit('connection-changed', v)"
    />

    <ConfigView v-else-if="activeTab === 'config'" :device="selectedDevice" />

    <OtaView v-else-if="activeTab === 'ota'" :device="selectedDevice" />
  </section>
</template>

<style scoped>
.main-area {
  padding: 14px;
  min-height: 0;
  overflow: hidden;
  height: 100%;
  display: flex;
  flex-direction: column;
}

.main-area > * {
  min-height: 0;
}

.discovery-tab {
  display: grid;
  gap: 12px;
  align-content: start;
}

.tab-toolbar {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 10px;
  border: 1px solid var(--line-soft);
  border-radius: 10px;
  background: var(--panel);
  padding: 10px;
}

.manual-add {
  display: grid;
  grid-template-columns: 240px 70px;
  gap: 8px;
}

.manual-add input,
.manual-add button {
  border: 1px solid var(--line-soft);
  border-radius: 8px;
  background: var(--bg-muted);
  color: var(--text-main);
  padding: 7px 10px;
  font-size: 12px;
}

.manual-add button {
  cursor: pointer;
}

@media (max-width: 900px) {
  .tab-toolbar {
    flex-direction: column;
    align-items: stretch;
  }

  .manual-add {
    grid-template-columns: 1fr;
  }
}
</style>
