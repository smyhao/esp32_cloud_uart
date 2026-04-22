<script setup lang="ts">
import type { DeviceInfo } from "../../types/device";
import DeviceCard from "./DeviceCard.vue";

defineProps<{
  devices: DeviceInfo[];
  selectedDeviceIp: string;
  compact?: boolean;
}>();

const emit = defineEmits<{
  (e: "select", deviceIP: string): void;
  (e: "open-tab", payload: { tab: "terminal" | "config" | "ota"; deviceIP: string }): void;
}>();
</script>

<template>
  <div class="device-list">
    <DeviceCard
      v-for="device in devices"
      :key="device.ip"
      :device="device"
      :compact="compact"
      :selected="selectedDeviceIp === device.ip"
      @select="emit('select', device.ip)"
      @open-tab="(tab) => emit('open-tab', { tab, deviceIP: device.ip })"
    />
    <p v-if="devices.length === 0" class="empty">暂无设备，请执行扫描或手动添加。</p>
  </div>
</template>

<style scoped>
.device-list {
  display: grid;
  gap: 10px;
}

.empty {
  font-size: 12px;
  color: var(--text-muted);
  border: 1px dashed var(--line-soft);
  border-radius: 8px;
  padding: 18px 12px;
  margin: 0;
}
</style>
