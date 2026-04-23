<script setup lang="ts">
import { ref } from "vue";
import type { AddDeviceInput, DeviceInfo } from "../../types/device";
import DeviceList from "../discovery/DeviceList.vue";
import ScanButton from "../discovery/ScanButton.vue";
import TerminalView from "../terminal/TerminalView.vue";
import ConfigView from "../config/ConfigView.vue";
import OtaView from "../ota/OtaView.vue";
import { parseAddDeviceInput } from "../../utils/deviceInput";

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
  (e: "add-device", input: AddDeviceInput): void;
}>();

const addIP = ref("");
const addError = ref("");

const submitAddDevice = () => {
  if (!addIP.value.trim()) {
    addError.value = "";
    return;
  }
  try {
    const parsed = parseAddDeviceInput(addIP.value);
    emit("add-device", parsed);
    addIP.value = "";
    addError.value = "";
  } catch (error) {
    addError.value = error instanceof Error ? error.message : String(error);
  }
};
</script>

<template>
  <section class="main-area">
    <div v-if="activeTab === 'discovery'" class="discovery-tab">
      <header class="tab-toolbar">
        <div class="toolbar-left">
          <h3>网络发现</h3>
          <ScanButton :loading="scanLoading" @scan="emit('scan')" />
        </div>
        <div class="manual-add">
          <input v-model="addIP" type="text" placeholder="手动添加，如 192.168.1.12:9091" @keydown.enter="submitAddDevice" />
          <button type="button" @click="submitAddDevice">添加</button>
        </div>
      </header>
      <p v-if="addError" class="manual-error">{{ addError }}</p>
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
  padding: 14px 14px 12px;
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
  animation: tab-fade 240ms ease;
}

.tab-toolbar {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 12px;
  border: 1px solid color-mix(in oklab, var(--line-soft) 74%, transparent);
  border-radius: var(--radius-md);
  background: linear-gradient(165deg, color-mix(in oklab, var(--panel-raised) 86%, transparent), var(--panel));
  padding: 10px 12px;
  box-shadow: var(--shadow-soft);
}

.toolbar-left {
  display: flex;
  align-items: center;
  gap: 10px;
}

.toolbar-left h3 {
  margin: 0;
  font-size: 14px;
  letter-spacing: 0.25px;
  color: var(--text-main);
}

.manual-add {
  display: grid;
  grid-template-columns: minmax(220px, 300px) 76px;
  gap: 8px;
}

.manual-add input,
.manual-add button {
  border: 1px solid color-mix(in oklab, var(--line-soft) 80%, transparent);
  border-radius: var(--radius-sm);
  background: color-mix(in oklab, var(--bg-muted) 88%, transparent);
  color: var(--text-main);
  padding: 9px 10px;
  font-size: 12px;
}

.manual-add button {
  cursor: pointer;
  font-weight: 600;
  background: linear-gradient(180deg, color-mix(in oklab, var(--panel-raised) 78%, transparent), transparent);
}

.manual-add button:hover {
  border-color: var(--accent);
  color: var(--accent);
}

.manual-error {
  margin: 0;
  font-size: 12px;
  color: var(--danger);
  line-height: 1.35;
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
