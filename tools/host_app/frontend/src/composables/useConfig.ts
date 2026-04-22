import { computed } from "vue";

const categoryMap: Record<string, string[]> = {
  WiFi: ["wifi_ssid", "wifi_password", "wifi_dhcp_enable", "wifi_static_ip", "wifi_gateway", "wifi_netmask"],
  Device: ["device_name", "admin_token", "admin_user", "admin_password"],
  UART1: ["uart1_baud", "uart1_data_bits", "uart1_stop_bits", "uart1_parity"],
  UART2: ["uart2_baud", "uart2_data_bits", "uart2_stop_bits", "uart2_parity"],
  Network: ["tcp_port_uart1", "tcp_port_uart2", "udp_port", "udp_discovery_enable", "target_ctrl_enable"],
  LED: ["status_led_enable", "status_led_gpio", "status_led_brightness", "status_led_order"]
};

export function useConfig(config: Record<string, string>) {
  const categorized = computed(() =>
    Object.entries(categoryMap).map(([name, keys]) => ({
      name,
      entries: keys
        .filter((key) => key in config)
        .map((key) => ({
          key,
          value: config[key]
        }))
    }))
  );

  return {
    categorized
  };
}
