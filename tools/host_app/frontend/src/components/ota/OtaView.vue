<script setup lang="ts">
import { computed, ref, watch } from "vue";
import type { DeviceInfo } from "../../types/device";
import { useDeviceStore } from "../../stores/device";
import { useSettingsStore } from "../../stores/settings";
import { backend } from "../../utils/backend";

const props = defineProps<{
  device: DeviceInfo | null;
}>();

const deviceStore = useDeviceStore();
const settingsStore = useSettingsStore();

const authUser = ref("admin");
const authPassword = ref("admin");
const firmwareURL = ref("");
const submitting = ref(false);
const lastResult = ref("");
const DEFAULT_UDP_PORT = 9090;

watch(
  () => props.device?.ip,
  (deviceIP) => {
    if (!deviceIP) {
      return;
    }
    const auth = settingsStore.settings.lastAuth[deviceIP];
    if (auth?.user) {
      authUser.value = auth.user;
    }
    if (auth?.password) {
      authPassword.value = auth.password;
    }
  },
  { immediate: true }
);

const urlError = computed(() => {
  if (!firmwareURL.value.trim()) {
    return "请输入 HTTPS 固件 URL";
  }
  if (!firmwareURL.value.trim().startsWith("https://")) {
    return "仅支持 https:// URL";
  }
  return "";
});

const log = (action: string, status: "success" | "fail" | "info", message: string) => {
  settingsStore.appendOperationLog({
    deviceIP: props.device?.ip ?? "",
    category: "ota",
    action,
    status,
    message
  });
  void settingsStore.save();
};

const resolveDeviceUDPPort = (device: DeviceInfo | null): number => {
  const udpPort = Number(device?.udpPort ?? DEFAULT_UDP_PORT);
  if (!Number.isInteger(udpPort) || udpPort < 1 || udpPort > 65535) {
    return DEFAULT_UDP_PORT;
  }
  return udpPort;
};

const triggerOTA = async () => {
  try {
    const device = props.device;
    if (!device) {
      throw new Error("请先选择设备");
    }
    const udpPort = resolveDeviceUDPPort(device);
    if (urlError.value) {
      throw new Error(urlError.value);
    }

    const ok = window.confirm(
      `确认触发 OTA？\n设备: ${device.ip}\nURL: ${firmwareURL.value.trim()}\n\n设备将开始下载并升级。`
    );
    if (!ok) {
      return;
    }

    submitting.value = true;
    settingsStore.setLastAuth(device.ip, authUser.value.trim(), authPassword.value.trim());
    await settingsStore.save();

    await deviceStore.withDeviceToken({
      deviceIP: device.ip,
      udpPort,
      user: authUser.value.trim(),
      password: authPassword.value.trim(),
      action: (token) => backend.triggerOTA(device.ip, udpPort, token, firmwareURL.value.trim())
    });
    lastResult.value = "OTA 已触发，设备将自行下载并升级。";
    log("trigger", "success", `OTA 已触发: ${firmwareURL.value.trim()}`);
  } catch (error) {
    lastResult.value = `OTA 触发失败: ${String(error)}`;
    log("trigger", "fail", lastResult.value);
    window.alert(lastResult.value);
  } finally {
    submitting.value = false;
  }
};
</script>

<template>
  <section class="ota-view">
    <article class="panel">
      <h3>OTA 升级</h3>
      <p class="meta">
        当前设备:
        <strong>{{ device?.name || "未选择" }}</strong>
        <span>{{ device?.ip || "N/A" }}</span>
      </p>

      <div class="grid">
        <label>
          <span>管理用户</span>
          <input v-model="authUser" type="text" placeholder="admin" />
        </label>
        <label>
          <span>管理密码</span>
          <input v-model="authPassword" type="password" placeholder="admin" />
        </label>
      </div>

      <label class="url-input">
        <span>固件 URL (HTTPS)</span>
        <input v-model="firmwareURL" type="url" placeholder="https://example.com/firmware.bin" />
      </label>
      <p class="error" v-if="urlError">{{ urlError }}</p>

      <button type="button" class="danger" :disabled="!device || submitting || Boolean(urlError)" @click="triggerOTA">
        {{ submitting ? "触发中..." : "开始 OTA" }}
      </button>

      <div class="tip">
        <strong>风险提示</strong>
        <p>OTA 属于高风险操作，请确保 URL 可访问、固件版本匹配且设备供电稳定。</p>
      </div>

      <p v-if="lastResult" class="result">{{ lastResult }}</p>
    </article>
  </section>
</template>

<style scoped>
.ota-view {
  display: grid;
  min-height: 0;
}

.panel {
  border: 1px solid var(--line-soft);
  border-radius: 12px;
  background: var(--panel);
  padding: 14px;
  display: grid;
  gap: 10px;
  align-content: start;
}

h3 {
  margin: 0;
  font-size: 16px;
}

.meta {
  margin: 0;
  display: flex;
  gap: 8px;
  align-items: center;
  color: var(--text-muted);
  font-size: 12px;
}

.meta strong {
  color: var(--text-main);
}

.grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 8px;
}

label {
  display: grid;
  gap: 4px;
}

label span {
  color: var(--text-muted);
  font-size: 11px;
}

input,
button {
  border: 1px solid var(--line-soft);
  border-radius: 8px;
  background: var(--bg-muted);
  color: var(--text-main);
  padding: 8px 10px;
  font-size: 12px;
}

.url-input input {
  width: 100%;
}

.danger {
  width: 140px;
  color: var(--danger);
  border-color: color-mix(in oklab, var(--danger) 55%, var(--line-soft));
  background: transparent;
  cursor: pointer;
}

.error {
  margin: 0;
  color: var(--danger);
  font-size: 12px;
}

.tip {
  border: 1px dashed color-mix(in oklab, var(--warn) 45%, var(--line-soft));
  border-radius: 8px;
  padding: 8px 10px;
  background: color-mix(in oklab, var(--warn) 10%, transparent);
}

.tip strong {
  display: block;
  color: var(--warn);
  font-size: 12px;
}

.tip p {
  margin: 4px 0 0;
  color: var(--text-muted);
  font-size: 12px;
}

.result {
  margin: 0;
  font-size: 12px;
  color: var(--text-main);
}

@media (max-width: 900px) {
  .grid {
    grid-template-columns: 1fr;
  }
}
</style>
