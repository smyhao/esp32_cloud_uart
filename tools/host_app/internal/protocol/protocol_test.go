package protocol

import "testing"

func TestParseDiscoveryResponse(t *testing.T) {
	input := "CLOUD_UART_RESPONSE|name=demo|ip=192.168.1.9|ver=1.0.1|tcp1=8081|tcp2=8082|online=1"
	device, err := ParseDiscoveryResponse(input)
	if err != nil {
		t.Fatalf("ParseDiscoveryResponse() error = %v", err)
	}
	if device.Name != "demo" {
		t.Fatalf("unexpected name: %s", device.Name)
	}
	if device.IP != "192.168.1.9" {
		t.Fatalf("unexpected IP: %s", device.IP)
	}
	if device.TCP1Port != 8081 || device.TCP2Port != 8082 {
		t.Fatalf("unexpected tcp ports: %d/%d", device.TCP1Port, device.TCP2Port)
	}
	if !device.Online {
		t.Fatalf("expected device online")
	}
}
