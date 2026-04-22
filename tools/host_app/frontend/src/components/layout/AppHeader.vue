<script setup lang="ts">
import type { DeviceInfo } from "../../types/device";

const props = defineProps<{
  activeTab: "discovery" | "terminal" | "config" | "ota";
  selectedDevice: DeviceInfo | null;
  tcpConnected: boolean;
  udpAuthenticated: boolean;
}>();

const emit = defineEmits<{
  (e: "switch-tab", tab: "discovery" | "terminal" | "config" | "ota"): void;
}>();

const tabs: Array<{ id: "discovery" | "terminal" | "config" | "ota"; label: string }> = [
  { id: "discovery", label: "发现" },
  { id: "terminal", label: "终端" },
  { id: "config", label: "配置" },
  { id: "ota", label: "OTA" }
];

const connectionLabel = () => (props.tcpConnected ? "TCP Connected" : "TCP Disconnected");
const authLabel = () => (props.udpAuthenticated ? "UDP Authenticated" : "Token Expired");
</script>

<template>
  <header class="header">
    <section class="identity">
      <h1>Cloud UART Manager</h1>
      <p>Industrial Host Tool</p>
    </section>

    <section class="device-state">
      <div class="device-text">
        <strong>{{ selectedDevice?.name || "未选择设备" }}</strong>
        <span>{{ selectedDevice?.ip || "N/A" }}</span>
      </div>
      <span class="pill" :class="selectedDevice?.online ? 'online' : 'offline'">
        {{ selectedDevice?.online ? "Online" : "Offline" }}
      </span>
      <span class="pill">{{ connectionLabel() }}</span>
      <span class="pill">{{ authLabel() }}</span>
    </section>

    <nav class="tabs">
      <button
        v-for="tab in tabs"
        :key="tab.id"
        type="button"
        :class="{ active: activeTab === tab.id }"
        @click="emit('switch-tab', tab.id)"
      >
        {{ tab.label }}
      </button>
    </nav>
  </header>
</template>

<style scoped>
.header {
  display: grid;
  grid-template-columns: 260px 1fr 340px;
  gap: 18px;
  padding: 14px 16px;
  border-bottom: 1px solid var(--line-soft);
  background: linear-gradient(180deg, color-mix(in oklab, var(--panel), #ffffff 2%) 0%, var(--panel) 100%);
}

.identity h1 {
  margin: 0;
  font-size: 17px;
  letter-spacing: 0.5px;
}

.identity p {
  margin: 4px 0 0;
  color: var(--text-muted);
  font-size: 12px;
}

.device-state {
  display: flex;
  align-items: center;
  gap: 8px;
  overflow: hidden;
}

.device-text {
  display: grid;
  margin-right: 8px;
}

.device-text strong {
  font-size: 13px;
}

.device-text span {
  font-size: 11px;
  color: var(--text-muted);
}

.pill {
  border: 1px solid var(--line-soft);
  border-radius: 999px;
  padding: 4px 8px;
  font-size: 11px;
  white-space: nowrap;
}

.pill.online {
  color: var(--ok);
  border-color: color-mix(in oklab, var(--ok) 45%, transparent);
}

.pill.offline {
  color: var(--danger);
  border-color: color-mix(in oklab, var(--danger) 45%, transparent);
}

.tabs {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 6px;
}

.tabs button {
  border: 1px solid var(--line-soft);
  background: transparent;
  color: var(--text-main);
  border-radius: 8px;
  cursor: pointer;
  font-weight: 600;
  font-size: 12px;
}

.tabs button:hover {
  border-color: var(--line-strong);
}

.tabs button.active {
  border-color: var(--accent);
  color: var(--accent);
  box-shadow: inset 0 -2px 0 0 var(--accent);
}

@media (max-width: 1100px) {
  .header {
    grid-template-columns: 1fr;
  }
}
</style>
