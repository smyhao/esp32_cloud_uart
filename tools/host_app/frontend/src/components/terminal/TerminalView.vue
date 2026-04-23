<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from "vue";
import type { QuickCommand } from "../../types/config";
import type { DeviceInfo } from "../../types/device";
import type { TerminalDataEvent, TerminalLine } from "../../types/terminal";
import { useDeviceStore } from "../../stores/device";
import { useSettingsStore } from "../../stores/settings";
import { onTerminalData, onTerminalDisconnect, backend } from "../../utils/backend";
import { bytesToHex, hexToBytes, textToBytes } from "../../utils/hex";

const props = defineProps<{
  device: DeviceInfo | null;
}>();

const emit = defineEmits<{
  (e: "connection-changed", value: boolean): void;
}>();

const deviceStore = useDeviceStore();
const settingsStore = useSettingsStore();

const terminalPanelRef = ref<HTMLElement | null>(null);
const lines = ref<TerminalLine[]>([]);
const sendBuffer = ref("");
const sendMode = ref<"text" | "hex">("text");
const displayMode = ref<"ascii" | "hex">("ascii");
const uartChannel = ref<"uart1" | "uart2">("uart1");
const appendNewline = ref(true);
const autoScroll = ref(true);
const pauseScroll = ref(false);
const connected = ref(false);

const timerEnabled = ref(false);
const timerIntervalMs = ref(1500);
let timerHandle: number | null = null;

const authUser = ref("admin");
const authPassword = ref("admin");

const quickName = ref("");
const quickContent = ref("");
const quickMode = ref<"text" | "hex">("text");
const quickAppendNewline = ref(false);
const quickConfirm = ref(false);
const panelHeightVh = ref(42);
const DEFAULT_UDP_PORT = 9090;

const serializableLines = computed(() =>
  lines.value.map((line) => ({
    id: line.id,
    timestamp: line.timestamp,
    direction: line.direction,
    text: displayMode.value === "ascii" ? line.asciiText : line.hexText
  }))
);

const filteredQuickCommands = computed(() =>
  settingsStore.quickCommands.filter((item) => !item.deviceIP || item.deviceIP === props.device?.ip)
);

const canConnect = computed(() => Boolean(props.device));
const terminalPanelStyle = computed(() => ({
  height: `${panelHeightVh.value}vh`
}));

const connectPort = computed(() => {
  if (!props.device) {
    return 0;
  }
  return uartChannel.value === "uart1" ? props.device.tcp1Port : props.device.tcp2Port;
});

const resolveDeviceUDPPort = (): number => {
  const port = Number(props.device?.udpPort ?? DEFAULT_UDP_PORT);
  if (!Number.isInteger(port) || port < 1 || port > 65535) {
    return DEFAULT_UDP_PORT;
  }
  return port;
};

const udpPortLabel = computed(() => resolveDeviceUDPPort());

const nowLabel = () => new Date().toLocaleTimeString("zh-CN", { hour12: false });
const id = () => `line-${Date.now()}-${Math.random().toString(16).slice(2, 8)}`;

const pushLine = (direction: TerminalLine["direction"], asciiText: string, hexText: string) => {
  lines.value.push({
    id: id(),
    direction,
    timestamp: nowLabel(),
    asciiText,
    hexText
  });
  if (lines.value.length > 2500) {
    lines.value = lines.value.slice(lines.value.length - 2000);
  }
  if (autoScroll.value && !pauseScroll.value) {
    nextTick(() => {
      const panel = terminalPanelRef.value;
      if (!panel) {
        return;
      }
      panel.scrollTop = panel.scrollHeight;
    });
  }
};

const logOperation = (action: string, status: "success" | "fail" | "info", message: string) => {
  settingsStore.appendOperationLog({
    deviceIP: props.device?.ip ?? "",
    category: "terminal",
    action,
    status,
    message
  });
  void settingsStore.save();
};

const loadDevicePreferences = () => {
  const deviceIP = props.device?.ip;
  if (!deviceIP) {
    return;
  }
  const item = settingsStore.getTerminalSettings(deviceIP);
  uartChannel.value = item.preferredUART;
  displayMode.value = item.displayMode;
  appendNewline.value = item.appendNewline;

  const auth = settingsStore.settings.lastAuth[deviceIP];
  if (auth?.user) {
    authUser.value = auth.user;
  }
  if (auth?.password) {
    authPassword.value = auth.password;
  }
};

const persistDevicePreferences = () => {
  const deviceIP = props.device?.ip;
  if (!deviceIP) {
    return;
  }
  settingsStore.upsertTerminalSettings({
    deviceIP,
    preferredUART: uartChannel.value,
    displayMode: displayMode.value,
    appendNewline: appendNewline.value,
    autoReconnect: false
  });
  void settingsStore.save();
};

watch([uartChannel, displayMode, appendNewline], persistDevicePreferences);
watch(
  () => props.device?.ip,
  () => {
    loadDevicePreferences();
    lines.value = [];
    connected.value = false;
    emit("connection-changed", false);
  }
);

const decodeEventHex = (rawHex: string): Uint8Array => {
  if (!rawHex) {
    return new Uint8Array();
  }
  const clean = rawHex.replace(/\s+/g, "");
  if (!clean) {
    return new Uint8Array();
  }
  return hexToBytes(clean);
};

const sendBytes = async (bytes: Uint8Array, source = "manual") => {
  if (bytes.length === 0) {
    return;
  }
  await backend.sendData(bytes);
  pushLine("tx", new TextDecoder().decode(bytes), bytesToHex(bytes));
  logOperation("send", "success", `${source} 发送 ${bytes.length} 字节`);
};

const connect = async () => {
  try {
    if (!props.device) {
      return;
    }
    await backend.connectTerminal(props.device.ip, connectPort.value);
    connected.value = true;
    emit("connection-changed", true);
    pushLine("info", `已连接 ${props.device.ip}:${connectPort.value}`, "");
    logOperation("connect", "success", `${props.device.ip}:${connectPort.value}`);
  } catch (error) {
    pushLine("error", `连接失败: ${String(error)}`, "");
    logOperation("connect", "fail", String(error));
  }
};

const disconnect = async () => {
  try {
    await backend.disconnectTerminal();
    connected.value = false;
    emit("connection-changed", false);
    pushLine("info", "终端连接已断开", "");
    logOperation("disconnect", "info", "手动断开连接");
  } catch (error) {
    pushLine("error", `断开失败: ${String(error)}`, "");
    logOperation("disconnect", "fail", String(error));
  }
};

const submitSend = async (options?: { clearAfterSend?: boolean; source?: string }) => {
  const clearAfterSend = options?.clearAfterSend ?? true;
  const source = options?.source ?? "manual";
  try {
    let bytes: Uint8Array;
    if (sendMode.value === "hex") {
      bytes = hexToBytes(sendBuffer.value);
    } else {
      const text = appendNewline.value ? `${sendBuffer.value}\n` : sendBuffer.value;
      bytes = textToBytes(text);
    }
    await sendBytes(bytes, source);
    if (clearAfterSend) {
      sendBuffer.value = "";
    }
  } catch (error) {
    pushLine("error", `发送失败: ${String(error)}`, "");
    logOperation("send", "fail", String(error));
  }
};

const submitManualSend = async () => {
  await submitSend({ clearAfterSend: true, source: "manual" });
};

const runQuickCommand = async (command: QuickCommand) => {
  try {
    if (command.confirmBeforeSend) {
      const ok = window.confirm(`确认发送快捷指令 "${command.name}" ?`);
      if (!ok) {
        return;
      }
    }
    const payload =
      command.mode === "hex"
        ? hexToBytes(command.content)
        : textToBytes(command.appendNewline ? `${command.content}\n` : command.content);
    await sendBytes(payload, `quick:${command.name}`);
  } catch (error) {
    pushLine("error", `快捷指令失败: ${String(error)}`, "");
    logOperation("quick", "fail", String(error));
  }
};

const addQuickCommand = async () => {
  if (!quickName.value.trim() || !quickContent.value.trim()) {
    window.alert("快捷指令名称和内容不能为空");
    return;
  }
  settingsStore.addQuickCommand({
    name: quickName.value.trim(),
    content: quickContent.value.trim(),
    mode: quickMode.value,
    appendNewline: quickAppendNewline.value,
    confirmBeforeSend: quickConfirm.value,
    deviceIP: props.device?.ip || undefined
  });
  await settingsStore.save();
  quickName.value = "";
  quickContent.value = "";
  quickMode.value = "text";
  quickAppendNewline.value = false;
  quickConfirm.value = false;
};

const removeQuickCommand = async (commandID: string) => {
  settingsStore.removeQuickCommand(commandID);
  await settingsStore.save();
};

const toggleTimer = async () => {
  if (!timerEnabled.value) {
    timerEnabled.value = true;
    timerHandle = window.setInterval(() => {
      void submitSend({ clearAfterSend: false, source: "timer" }).catch((error: unknown) => {
        pushLine("error", `定时发送失败: ${String(error)}`, "");
      });
    }, Math.max(100, timerIntervalMs.value));
    logOperation("timer", "info", `定时发送开启 ${timerIntervalMs.value}ms`);
    return;
  }
  timerEnabled.value = false;
  if (timerHandle !== null) {
    window.clearInterval(timerHandle);
    timerHandle = null;
  }
  logOperation("timer", "info", "定时发送已关闭");
};

const clearTerminal = () => {
  lines.value = [];
};

const handleTerminalData = (event: TerminalDataEvent) => {
  if (props.device && event.deviceIP !== props.device.ip) {
    return;
  }
  const bytes = decodeEventHex(event.rawHex);
  pushLine("rx", event.asciiText, bytesToHex(bytes));
};

const handleDisconnect = (payload: { deviceIP: string; error: string }) => {
  if (props.device && payload.deviceIP !== props.device.ip) {
    return;
  }
  connected.value = false;
  emit("connection-changed", false);
  pushLine("error", payload.error ? `连接异常断开: ${payload.error}` : "连接已断开", "");
  logOperation("disconnect", "fail", payload.error || "连接断开");
};

let offData: () => void = () => {};
let offDisconnect: () => void = () => {};

onMounted(() => {
  loadDevicePreferences();
  offData = onTerminalData(handleTerminalData);
  offDisconnect = onTerminalDisconnect(handleDisconnect);
});

onBeforeUnmount(() => {
  if (timerHandle !== null) {
    window.clearInterval(timerHandle);
    timerHandle = null;
  }
  offData();
  offDisconnect();
});

const authenticate = async () => {
  try {
    if (!props.device) {
      return;
    }
    const udpPort = resolveDeviceUDPPort();
    const token = await deviceStore.ensureAuth(props.device.ip, udpPort, authUser.value, authPassword.value);
    settingsStore.setLastAuth(props.device.ip, authUser.value, authPassword.value);
    await settingsStore.save();
    logOperation("auth", "success", `UDP(${udpPort}) token 获取成功: ${token.slice(0, 6)}***`);
  } catch (error) {
    pushLine("error", `认证失败: ${String(error)}`, "");
    logOperation("auth", "fail", String(error));
  }
};
</script>

<template>
  <section class="terminal-view">
    <header class="toolbar">
      <div class="group">
        <label>UART</label>
        <select v-model="uartChannel">
          <option value="uart1">UART1</option>
          <option value="uart2">UART2</option>
        </select>
        <span class="status-chip">TCP {{ connectPort }}</span>
        <span class="status-chip">UDP {{ udpPortLabel }}</span>

        <button type="button" :disabled="!canConnect || connected" @click="connect">连接</button>
        <button type="button" :disabled="!connected" @click="disconnect">断开</button>
      </div>

      <div class="group">
        <label>显示</label>
        <select v-model="displayMode">
          <option value="ascii">ASCII</option>
          <option value="hex">HEX</option>
        </select>
        <label class="switch"><input v-model="autoScroll" type="checkbox" />自动滚动</label>
        <label class="switch"><input v-model="pauseScroll" type="checkbox" />暂停滚动</label>
        <label class="slider-wrap">
          <span>显示区高度</span>
          <input v-model.number="panelHeightVh" class="height-slider" type="range" min="28" max="68" step="1" />
          <strong>{{ panelHeightVh }}vh</strong>
        </label>
      </div>

      <div class="group auth-box">
        <input v-model="authUser" type="text" placeholder="管理用户" />
        <input v-model="authPassword" type="password" placeholder="管理密码" />
        <button type="button" @click="authenticate">认证</button>
      </div>
    </header>

    <section class="terminal-shell" :style="terminalPanelStyle">
      <header class="terminal-head">
        <strong>实时控制台</strong>
        <span>{{ serializableLines.length }} 行</span>
      </header>
      <main ref="terminalPanelRef" class="terminal-panel">
        <div
          v-for="line in serializableLines"
          :key="line.id"
          class="line"
          :class="{
            rx: line.direction === 'rx',
            tx: line.direction === 'tx',
            info: line.direction === 'info',
            error: line.direction === 'error'
          }"
        >
          <span class="ts">{{ line.timestamp }}</span>
          <span class="dir">{{ line.direction.toUpperCase() }}</span>
          <span class="text">{{ line.text }}</span>
        </div>
      </main>
    </section>

    <section class="send-area">
      <div class="send-line">
        <select v-model="sendMode">
          <option value="text">文本发送</option>
          <option value="hex">HEX 发送</option>
        </select>
        <input
          v-model="sendBuffer"
          type="text"
          :placeholder="sendMode === 'text' ? '输入发送文本' : '输入 HEX，如 41 54 0D 0A'"
          @keydown.enter="submitManualSend"
        />
        <label class="switch"><input v-model="appendNewline" type="checkbox" />追加换行</label>
        <button type="button" :disabled="!connected" @click="submitManualSend">发送</button>
        <button type="button" @click="clearTerminal">清屏</button>
      </div>

      <div class="timer-line">
        <label>定时发送</label>
        <input v-model.number="timerIntervalMs" type="number" min="100" />
        <span>ms</span>
        <button type="button" :disabled="!connected" @click="toggleTimer">
          {{ timerEnabled ? "停止" : "启动" }}
        </button>
      </div>
    </section>

    <section class="quick-area">
      <h3>快捷指令</h3>
      <div class="quick-editor">
        <input v-model="quickName" type="text" placeholder="名称" />
        <input v-model="quickContent" type="text" placeholder="内容" />
        <select v-model="quickMode">
          <option value="text">text</option>
          <option value="hex">hex</option>
        </select>
        <label class="switch"><input v-model="quickAppendNewline" type="checkbox" />换行</label>
        <label class="switch"><input v-model="quickConfirm" type="checkbox" />发送前确认</label>
        <button type="button" @click="addQuickCommand">添加</button>
      </div>
      <div class="quick-list">
        <button v-for="item in filteredQuickCommands" :key="item.id" type="button" class="quick-pill" @click="runQuickCommand(item)">
          {{ item.name }}
          <span class="remove" @click.stop="removeQuickCommand(item.id)">×</span>
        </button>
      </div>
    </section>
  </section>
</template>

<style scoped>
.terminal-view {
  display: grid;
  grid-template-rows: auto 1fr auto auto;
  gap: 12px;
  min-height: 0;
  height: 100%;
  overflow: hidden;
  animation: tab-fade 220ms ease;
}

.toolbar {
  display: grid;
  gap: 9px;
  background: linear-gradient(165deg, color-mix(in oklab, var(--panel-raised) 88%, transparent), var(--panel));
  border: 1px solid color-mix(in oklab, var(--line-soft) 72%, transparent);
  border-radius: var(--radius-md);
  padding: 10px 12px;
  box-shadow: var(--shadow-soft);
}

.group {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 8px;
}

.group label {
  color: var(--text-muted);
  font-size: 12px;
}

.status-chip {
  border: 1px solid color-mix(in oklab, var(--line-soft) 72%, transparent);
  border-radius: 999px;
  padding: 2px 8px;
  font-size: 11px;
  color: var(--text-dim);
  background: color-mix(in oklab, var(--bg-muted) 60%, transparent);
}

select,
input,
button {
  border: 1px solid color-mix(in oklab, var(--line-soft) 78%, transparent);
  border-radius: var(--radius-sm);
  background: color-mix(in oklab, var(--bg-muted) 88%, transparent);
  color: var(--text-main);
  padding: 8px 10px;
  font-size: 12px;
}

button {
  cursor: pointer;
  background: linear-gradient(180deg, color-mix(in oklab, var(--panel-raised) 74%, transparent), transparent);
  font-weight: 600;
}

button:hover {
  border-color: var(--accent);
  color: var(--accent);
}

.switch {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  font-size: 12px;
}

.slider-wrap {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  border: 1px solid color-mix(in oklab, var(--line-soft) 74%, transparent);
  border-radius: var(--radius-sm);
  padding: 4px 8px;
  background: color-mix(in oklab, var(--bg-muted) 44%, transparent);
}

.slider-wrap span {
  color: var(--text-muted);
  font-size: 11px;
}

.slider-wrap strong {
  min-width: 42px;
  font-size: 11px;
  color: var(--accent);
  text-align: right;
}

.height-slider {
  width: 128px;
  padding: 0;
  background: transparent;
  border: none;
}

.auth-box {
  display: grid;
  grid-template-columns: 120px 160px auto;
  gap: 8px;
}

.terminal-shell {
  min-height: 280px;
  max-height: 72vh;
  border-radius: var(--radius-md);
  border: 1px solid color-mix(in oklab, var(--line-soft) 72%, transparent);
  background: linear-gradient(180deg, #0f151d 0%, #0b1016 100%);
  display: grid;
  grid-template-rows: auto 1fr;
  box-shadow: var(--shadow-strong);
}

.terminal-head {
  display: flex;
  justify-content: space-between;
  align-items: center;
  border-bottom: 1px solid color-mix(in oklab, var(--line-soft) 70%, transparent);
  padding: 8px 10px;
}

.terminal-head strong {
  font-size: 12px;
  letter-spacing: 0.4px;
  color: color-mix(in oklab, var(--accent) 85%, #ffffff 3%);
}

.terminal-head span {
  font-size: 11px;
  color: var(--text-dim);
}

.terminal-panel {
  min-height: 0;
  overflow: auto;
  padding: 10px;
  font-family: "JetBrains Mono", "Cascadia Mono", Consolas, monospace;
}

.line {
  display: grid;
  grid-template-columns: 70px 48px 1fr;
  gap: 8px;
  font-size: 12px;
  line-height: 1.5;
}

.line + .line {
  margin-top: 3px;
}

.line .ts {
  color: #6d8298;
}

.line .dir {
  color: #7d94ad;
}

.line .text {
  white-space: pre-wrap;
  word-break: break-word;
}

.line.rx .text {
  color: #d4e7f7;
}

.line.tx .text {
  color: #f7c974;
}

.line.info .text {
  color: #8ad46e;
}

.line.error .text {
  color: #ff8c84;
}

.send-area,
.quick-area {
  border: 1px solid color-mix(in oklab, var(--line-soft) 72%, transparent);
  border-radius: var(--radius-md);
  background: linear-gradient(165deg, color-mix(in oklab, var(--panel-raised) 84%, transparent), var(--panel));
  padding: 10px;
  display: grid;
  gap: 8px;
  box-shadow: var(--shadow-soft);
}

.send-line {
  display: grid;
  grid-template-columns: 120px 1fr auto auto auto;
  gap: 8px;
}

.timer-line {
  display: flex;
  gap: 8px;
  align-items: center;
}

.timer-line input {
  width: 110px;
}

.quick-area h3 {
  margin: 0;
  font-size: 13px;
  color: color-mix(in oklab, var(--accent) 88%, #ffffff 3%);
}

.quick-editor {
  display: grid;
  grid-template-columns: 150px 1fr 90px auto auto 70px;
  gap: 8px;
  align-items: center;
}

.quick-list {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
}

.quick-pill {
  border: 1px solid color-mix(in oklab, var(--line-soft) 75%, transparent);
  border-radius: 999px;
  padding: 6px 10px;
  display: inline-flex;
  align-items: center;
  gap: 8px;
  background: color-mix(in oklab, var(--bg-muted) 50%, transparent);
}

.remove {
  display: inline-flex;
  width: 16px;
  height: 16px;
  align-items: center;
  justify-content: center;
  border-radius: 50%;
  background: color-mix(in oklab, var(--danger) 15%, transparent);
  color: var(--danger);
  font-size: 11px;
}

@media (max-width: 1200px) {
  .send-line,
  .quick-editor,
  .auth-box {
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
