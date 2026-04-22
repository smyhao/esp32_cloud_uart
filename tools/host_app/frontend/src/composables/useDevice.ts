import { storeToRefs } from "pinia";
import { useDeviceStore } from "../stores/device";

export function useDevice() {
  const deviceStore = useDeviceStore();
  const refs = storeToRefs(deviceStore);
  return {
    ...refs,
    ...deviceStore
  };
}
