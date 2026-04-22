<script setup lang="ts">
defineProps<{
  loading: boolean;
}>();

const emit = defineEmits<{
  (e: "scan"): void;
}>();
</script>

<template>
  <button class="scan-btn" type="button" :disabled="loading" @click="emit('scan')">
    <span v-if="loading">扫描中...</span>
    <span v-else>扫描设备</span>
  </button>
</template>

<style scoped>
.scan-btn {
  border: 1px solid var(--line-strong);
  background: linear-gradient(135deg, var(--accent) 0%, #cc8f29 100%);
  color: #18140c;
  font-weight: 700;
  border-radius: 8px;
  padding: 8px 12px;
  cursor: pointer;
}

.scan-btn:disabled {
  cursor: wait;
  opacity: 0.7;
}
</style>
