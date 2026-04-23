<script setup lang="ts">
import { computed, ref } from "vue";
import type { AddDeviceInput, DeviceInfo } from "../../types/device";
import ScanButton from "../discovery/ScanButton.vue";
import DeviceList from "../discovery/DeviceList.vue";
import { parseAddDeviceInput } from "../../utils/deviceInput";

const props = defineProps<{
  devices: DeviceInfo[];
  selectedDeviceIp: string;
  scanLoading: boolean;
}>();

const emit = defineEmits<{
  (e: "scan"): void;
  (e: "select-device", deviceIP: string): void;
  (e: "add-device", input: AddDeviceInput): void;
  (e: "open-tab", payload: { tab: "terminal" | "config" | "ota"; deviceIP: string }): void;
}>();

const keyword = ref("");
const manualIP = ref("");
const manualError = ref("");

const filteredDevices = computed(() => {
  const q = keyword.value.trim().toLowerCase();
  if (!q) {
    return props.devices;
  }
  return props.devices.filter((item) => item.name.toLowerCase().includes(q) || item.ip.includes(q));
});

const submitAdd = () => {
  if (!manualIP.value.trim()) {
    manualError.value = "";
    return;
  }
  try {
    const parsed = parseAddDeviceInput(manualIP.value);
    emit("add-device", parsed);
    manualIP.value = "";
    manualError.value = "";
  } catch (error) {
    manualError.value = error instanceof Error ? error.message : String(error);
  }
};
</script>

<template>
  <aside class="sidebar">
    <div class="toolbar">
      <div class="toolbar-head">
        <h3>设备面板</h3>
        <span>{{ filteredDevices.length }} 台</span>
      </div>
      <ScanButton :loading="scanLoading" @scan="emit('scan')" />
      <input v-model="keyword" type="search" placeholder="按名称或 IP 搜索" />
      <div class="manual">
        <input v-model="manualIP" type="text" placeholder="手动添加，如 192.168.1.12:9091" @keydown.enter="submitAdd" />
        <button type="button" @click="submitAdd">添加</button>
      </div>
      <p class="manual-tip">支持输入 `IP` 或 `IP:端口`，端口范围 1-65535。</p>
      <p v-if="manualError" class="manual-error">{{ manualError }}</p>
    </div>

    <DeviceList
      :devices="filteredDevices"
      :selected-device-ip="selectedDeviceIp"
      compact
      @select="(ip) => emit('select-device', ip)"
      @open-tab="(payload) => emit('open-tab', payload)"
    />
  </aside>
</template>

<style scoped>
.sidebar {
  background:
    linear-gradient(180deg, color-mix(in oklab, var(--panel) 96%, #ffffff 3%) 0%, var(--panel-2) 100%);
  border-right: 1px solid var(--line-soft);
  padding: 14px 12px 12px;
  display: grid;
  grid-template-rows: auto 1fr;
  gap: 12px;
  overflow: hidden;
}

.toolbar {
  display: grid;
  gap: 9px;
  border: 1px solid color-mix(in oklab, var(--line-soft) 75%, transparent);
  border-radius: var(--radius-md);
  background: linear-gradient(170deg, color-mix(in oklab, var(--panel-raised) 88%, transparent), var(--panel));
  padding: 10px;
}

.toolbar-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.toolbar-head h3 {
  margin: 0;
  font-size: 13px;
  letter-spacing: 0.25px;
}

.toolbar-head span {
  font-size: 11px;
  color: var(--text-dim);
  border: 1px solid color-mix(in oklab, var(--line-soft) 70%, transparent);
  border-radius: 999px;
  padding: 2px 8px;
}

input {
  border: 1px solid color-mix(in oklab, var(--line-soft) 80%, transparent);
  border-radius: var(--radius-sm);
  background: color-mix(in oklab, var(--bg-muted) 88%, transparent);
  color: var(--text-main);
  padding: 9px 10px;
  font-size: 12px;
  box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.03);
}

.manual {
  display: grid;
  grid-template-columns: 1fr 70px;
  gap: 8px;
}

.manual button {
  border: 1px solid color-mix(in oklab, var(--line-soft) 80%, transparent);
  background: linear-gradient(180deg, color-mix(in oklab, var(--panel-raised) 85%, transparent), transparent);
  color: var(--text-main);
  border-radius: var(--radius-sm);
  cursor: pointer;
  font-size: 12px;
  font-weight: 600;
}

.manual button:hover {
  border-color: var(--accent);
  color: var(--accent);
  box-shadow: inset 0 0 0 1px color-mix(in oklab, var(--accent) 22%, transparent);
}

.manual-tip {
  margin: 0;
  color: var(--text-dim);
  font-size: 11px;
  line-height: 1.35;
}

.manual-error {
  margin: 0;
  color: var(--danger);
  font-size: 11px;
  line-height: 1.35;
}
</style>
