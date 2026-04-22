import { computed } from "vue";
import { useSettingsStore } from "../stores/settings";

export function useTerminal(deviceIP: string) {
  const settingsStore = useSettingsStore();

  const terminalSettings = computed(() => settingsStore.getTerminalSettings(deviceIP));

  return {
    terminalSettings
  };
}
