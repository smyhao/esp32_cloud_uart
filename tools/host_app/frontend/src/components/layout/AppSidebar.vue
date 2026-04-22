<script setup lang="ts">
import { computed, ref } from "vue";
import type { DeviceInfo } from "../../types/device";
import ScanButton from "../discovery/ScanButton.vue";
import DeviceList from "../discovery/DeviceList.vue";

const props = defineProps<{
  devices: DeviceInfo[];
  selectedDeviceIp: string;
  scanLoading: boolean;
}>();

const emit = defineEmits<{
  (e: "scan"): void;
  (e: "select-device", deviceIP: string): void;
  (e: "add-device", ip: string): void;
  (e: "open-tab", payload: { tab: "terminal" | "config" | "ota"; deviceIP: string }): void;
}>();

const keyword = ref("");
const manualIP = ref("");

const filteredDevices = computed(() => {
  const q = keyword.value.trim().toLowerCase();
  if (!q) {
    return props.devices;
  }
  return props.devices.filter((item) => item.name.toLowerCase().includes(q) || item.ip.includes(q));
});

const submitAdd = () => {
  const ip = manualIP.value.trim();
  if (!ip) {
    return;
  }
  emit("add-device", ip);
  manualIP.value = "";
};
</script>

<template>
  <aside class="sidebar">
    <div class="toolbar">
      <ScanButton :loading="scanLoading" @scan="emit('scan')" />
      <input v-model="keyword" type="search" placeholder="按名称或 IP 搜索" />
      <div class="manual">
        <input v-model="manualIP" type="text" placeholder="手动添加 IP，例如 192.168.1.12" @keydown.enter="submitAdd" />
        <button type="button" @click="submitAdd">添加</button>
      </div>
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
  background: color-mix(in oklab, var(--panel), #ffffff 1%);
  border-right: 1px solid var(--line-soft);
  padding: 14px 12px;
  display: grid;
  grid-template-rows: auto 1fr;
  gap: 12px;
  overflow: hidden;
}

.toolbar {
  display: grid;
  gap: 8px;
}

input {
  border: 1px solid var(--line-soft);
  border-radius: 8px;
  background: var(--bg-muted);
  color: var(--text-main);
  padding: 8px 10px;
  font-size: 12px;
}

.manual {
  display: grid;
  grid-template-columns: 1fr 62px;
  gap: 6px;
}

.manual button {
  border: 1px solid var(--line-soft);
  background: transparent;
  color: var(--text-main);
  border-radius: 8px;
  cursor: pointer;
  font-size: 12px;
}

.manual button:hover {
  border-color: var(--accent);
  color: var(--accent);
}
</style>
