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

const connectionLabel = () => (props.tcpConnected ? "TCP 已连接" : "TCP 未连接");
const authLabel = () => (props.udpAuthenticated ? "UDP 已认证" : "Token 过期");
const udpPortLabel = () => `UDP ${props.selectedDevice?.udpPort || 9090}`;
</script>

<template>
  <header class="header">
    <section class="identity">
      <p class="eyebrow">Industrial Device Console</p>
      <h1>Cloud UART Manager</h1>
      <p>现场串口云网关管理台</p>
    </section>

    <section class="device-state">
      <div class="device-text">
        <strong>{{ selectedDevice?.name || "未选择设备" }}</strong>
        <span>{{ selectedDevice?.ip || "N/A" }}</span>
      </div>
      <div class="pill-row">
        <span class="pill" :class="selectedDevice?.online ? 'online' : 'offline'">
          {{ selectedDevice?.online ? "在线" : "离线" }}
        </span>
        <span class="pill">{{ connectionLabel() }}</span>
        <span class="pill">{{ authLabel() }}</span>
        <span class="pill neutral">{{ udpPortLabel() }}</span>
      </div>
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
  grid-template-columns: minmax(220px, 280px) 1fr minmax(280px, 360px);
  gap: 16px;
  padding: 16px;
  border-bottom: 1px solid var(--line-soft);
  background:
    linear-gradient(180deg, color-mix(in oklab, var(--panel), #ffffff 3%) 0%, var(--panel-2) 100%);
  box-shadow: inset 0 -1px 0 color-mix(in oklab, var(--line-soft) 60%, transparent);
}

.identity {
  display: grid;
  align-content: center;
}

.eyebrow {
  margin: 0 0 4px;
  font-size: 10px;
  letter-spacing: 1.7px;
  text-transform: uppercase;
  color: color-mix(in oklab, var(--accent) 70%, var(--text-muted));
}

.identity h1 {
  margin: 0;
  font-size: 20px;
  letter-spacing: 0.2px;
}

.identity p {
  margin: 4px 0 0;
  color: var(--text-muted);
  font-size: 12px;
}

.device-state {
  display: grid;
  gap: 8px;
  align-content: center;
  border: 1px solid color-mix(in oklab, var(--line-soft) 70%, transparent);
  border-radius: var(--radius-md);
  background:
    linear-gradient(160deg, color-mix(in oklab, var(--panel-raised) 88%, #ffffff 4%) 0%, var(--panel) 100%);
  padding: 10px 12px;
  box-shadow: var(--shadow-soft);
}

.pill-row {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 8px;
  overflow: hidden;
}

.device-text {
  display: grid;
}

.device-text strong {
  font-size: 14px;
}

.device-text span {
  font-size: 12px;
  color: var(--text-dim);
}

.pill {
  border: 1px solid color-mix(in oklab, var(--line-soft) 75%, transparent);
  border-radius: 999px;
  padding: 4px 10px;
  font-size: 11px;
  white-space: nowrap;
  background: color-mix(in oklab, var(--bg-muted) 85%, transparent);
}

.pill.online {
  color: var(--ok);
  border-color: color-mix(in oklab, var(--ok) 58%, transparent);
  box-shadow: inset 0 0 0 1px color-mix(in oklab, var(--ok) 18%, transparent);
}

.pill.offline {
  color: var(--danger);
  border-color: color-mix(in oklab, var(--danger) 58%, transparent);
  box-shadow: inset 0 0 0 1px color-mix(in oklab, var(--danger) 16%, transparent);
}

.pill.neutral {
  color: var(--accent);
  border-color: color-mix(in oklab, var(--accent) 56%, transparent);
}

.tabs {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 8px;
  align-items: stretch;
}

.tabs button {
  border: 1px solid color-mix(in oklab, var(--line-soft) 75%, transparent);
  background: linear-gradient(180deg, color-mix(in oklab, var(--panel-raised) 72%, transparent), transparent);
  color: var(--text-main);
  border-radius: var(--radius-sm);
  cursor: pointer;
  font-weight: 600;
  font-size: 13px;
  min-height: 38px;
}

.tabs button:hover {
  border-color: color-mix(in oklab, var(--accent) 45%, var(--line-soft));
  transform: translateY(-1px);
}

.tabs button.active {
  border-color: var(--accent);
  color: color-mix(in oklab, var(--accent) 90%, white 4%);
  box-shadow:
    inset 0 -2px 0 0 var(--accent),
    0 0 0 1px color-mix(in oklab, var(--accent) 18%, transparent);
  background: linear-gradient(180deg, color-mix(in oklab, var(--accent) 22%, transparent), transparent);
}

@media (max-width: 1100px) {
  .header {
    grid-template-columns: 1fr;
    gap: 12px;
    padding: 12px;
  }
}
</style>
