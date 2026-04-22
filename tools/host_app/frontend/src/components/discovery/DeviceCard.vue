<script setup lang="ts">
import type { DeviceInfo } from "../../types/device";

defineProps<{
  device: DeviceInfo;
  selected: boolean;
  compact?: boolean;
}>();

const emit = defineEmits<{
  (e: "select"): void;
  (e: "open-tab", tab: "terminal" | "config" | "ota"): void;
}>();
</script>

<template>
  <article class="device-card" :class="{ selected, compact }" @click="emit('select')">
    <header class="card-header">
      <h4>{{ device.name || "Unnamed Device" }}</h4>
      <span class="online-dot" :class="device.online ? 'online' : 'offline'">
        {{ device.online ? "Online" : "Offline" }}
      </span>
    </header>
    <div class="meta-grid">
      <div><span>IP</span><strong>{{ device.ip }}</strong></div>
      <div><span>版本</span><strong>{{ device.version || "-" }}</strong></div>
      <div><span>UART1</span><strong>{{ device.tcp1Port }}</strong></div>
      <div><span>UART2</span><strong>{{ device.tcp2Port }}</strong></div>
    </div>
    <footer v-if="!compact" class="actions" @click.stop>
      <button type="button" @click="emit('open-tab', 'terminal')">终端</button>
      <button type="button" @click="emit('open-tab', 'config')">配置</button>
      <button type="button" @click="emit('open-tab', 'ota')">OTA</button>
    </footer>
  </article>
</template>

<style scoped>
.device-card {
  border: 1px solid var(--line-soft);
  background: linear-gradient(165deg, var(--panel) 0%, var(--panel-2) 100%);
  border-radius: 10px;
  padding: 10px;
  cursor: pointer;
  transition: border-color 0.2s ease, transform 0.2s ease;
}

.device-card:hover {
  border-color: var(--line-strong);
  transform: translateY(-1px);
}

.device-card.selected {
  border-color: var(--accent);
  box-shadow: inset 3px 0 0 0 var(--accent);
}

.card-header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  margin-bottom: 8px;
  gap: 10px;
}

.card-header h4 {
  margin: 0;
  font-size: 14px;
}

.online-dot {
  font-size: 11px;
  padding: 2px 8px;
  border-radius: 999px;
  border: 1px solid transparent;
}

.online-dot.online {
  color: var(--ok);
  border-color: color-mix(in oklab, var(--ok) 40%, transparent);
}

.online-dot.offline {
  color: var(--danger);
  border-color: color-mix(in oklab, var(--danger) 40%, transparent);
}

.meta-grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 8px;
  font-size: 12px;
}

.meta-grid div {
  display: flex;
  flex-direction: column;
  gap: 4px;
}

.meta-grid span {
  color: var(--text-muted);
}

.actions {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 8px;
  margin-top: 12px;
}

.actions button {
  border: 1px solid var(--line-soft);
  background: transparent;
  color: var(--text-main);
  border-radius: 7px;
  padding: 6px 0;
  font-size: 12px;
  cursor: pointer;
}

.actions button:hover {
  border-color: var(--accent);
  color: var(--accent);
}

.device-card.compact .meta-grid {
  grid-template-columns: 1fr;
}

.device-card.compact .actions {
  display: none;
}
</style>
