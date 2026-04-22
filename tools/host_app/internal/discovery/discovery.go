package discovery

import (
	"errors"
	"fmt"
	"net"
	"sort"
	"strings"
	"time"

	"cloud_uart_manager/internal/model"
	"cloud_uart_manager/internal/protocol"
)

const (
	DefaultUDPPort  = 9090
	defaultReadSize = 2048
)

type Scanner struct {
	UDPPort int
}

func NewScanner(udpPort int) *Scanner {
	if udpPort <= 0 {
		udpPort = DefaultUDPPort
	}
	return &Scanner{
		UDPPort: udpPort,
	}
}

func (s *Scanner) Scan(timeout time.Duration) ([]model.DeviceInfo, error) {
	if timeout <= 0 {
		timeout = 2 * time.Second
	}

	conn, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4zero, Port: 0})
	if err != nil {
		return nil, fmt.Errorf("listen udp failed: %w", err)
	}
	defer conn.Close()

	targets := scanTargets(s.UDPPort)
	if len(targets) == 0 {
		targets = []*net.UDPAddr{{IP: net.IPv4bcast, Port: s.UDPPort}}
	}

	payload := []byte(protocol.DiscoveryRequest)
	for i := 0; i < 2; i++ {
		for _, target := range targets {
			_, _ = conn.WriteToUDP(payload, target)
		}
		time.Sleep(120 * time.Millisecond)
	}

	deadline := time.Now().Add(timeout)
	_ = conn.SetReadDeadline(deadline)

	deviceMap := map[string]model.DeviceInfo{}
	buffer := make([]byte, defaultReadSize)
	for {
		n, addr, err := conn.ReadFromUDP(buffer)
		if err != nil {
			if isTimeout(err) {
				break
			}
			return nil, fmt.Errorf("read discovery response failed: %w", err)
		}

		device, err := protocol.ParseDiscoveryResponse(string(buffer[:n]))
		if err != nil {
			continue
		}
		if strings.TrimSpace(device.IP) == "" {
			device.IP = addr.IP.String()
		}
		deviceMap[device.IP] = device
	}

	devices := make([]model.DeviceInfo, 0, len(deviceMap))
	for _, device := range deviceMap {
		devices = append(devices, device)
	}

	return devices, nil
}

func scanTargets(udpPort int) []*net.UDPAddr {
	targetMap := map[string]*net.UDPAddr{}
	addTarget := func(ip net.IP) {
		ip4 := ip.To4()
		if ip4 == nil {
			return
		}
		key := ip4.String()
		targetMap[key] = &net.UDPAddr{IP: ip4, Port: udpPort}
	}

	addTarget(net.IPv4bcast)

	ifaces, err := net.Interfaces()
	if err != nil {
		return mapValuesSorted(targetMap)
	}

	for _, iface := range ifaces {
		if iface.Flags&net.FlagUp == 0 || iface.Flags&net.FlagLoopback != 0 {
			continue
		}
		addrs, err := iface.Addrs()
		if err != nil {
			continue
		}
		for _, addr := range addrs {
			ipNet, ok := addr.(*net.IPNet)
			if !ok || ipNet.IP == nil {
				continue
			}
			ip := ipNet.IP.To4()
			mask := ipNet.Mask
			if ip == nil || len(mask) != 4 {
				continue
			}

			broadcast := net.IPv4(
				ip[0]|^mask[0],
				ip[1]|^mask[1],
				ip[2]|^mask[2],
				ip[3]|^mask[3],
			)
			addTarget(broadcast)
		}
	}

	return mapValuesSorted(targetMap)
}

func mapValuesSorted(m map[string]*net.UDPAddr) []*net.UDPAddr {
	keys := make([]string, 0, len(m))
	for key := range m {
		keys = append(keys, key)
	}
	sort.Strings(keys)

	values := make([]*net.UDPAddr, 0, len(keys))
	for _, key := range keys {
		values = append(values, m[key])
	}
	return values
}

func (s *Scanner) Probe(ip string, timeout time.Duration) (*model.DeviceInfo, error) {
	if timeout <= 0 {
		timeout = 2 * time.Second
	}

	targetIP := net.ParseIP(strings.TrimSpace(ip))
	if targetIP == nil {
		return nil, fmt.Errorf("invalid IP address: %q", ip)
	}

	conn, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4zero, Port: 0})
	if err != nil {
		return nil, fmt.Errorf("listen udp failed: %w", err)
	}
	defer conn.Close()

	target := &net.UDPAddr{IP: targetIP, Port: s.UDPPort}
	if _, err := conn.WriteToUDP([]byte(protocol.DiscoveryRequest), target); err != nil {
		return nil, fmt.Errorf("send probe failed: %w", err)
	}
	_ = conn.SetReadDeadline(time.Now().Add(timeout))

	buffer := make([]byte, defaultReadSize)
	for {
		n, addr, err := conn.ReadFromUDP(buffer)
		if err != nil {
			if isTimeout(err) {
				break
			}
			return nil, fmt.Errorf("read probe response failed: %w", err)
		}
		if !addr.IP.Equal(targetIP) {
			continue
		}

		device, err := protocol.ParseDiscoveryResponse(string(buffer[:n]))
		if err != nil {
			continue
		}
		if strings.TrimSpace(device.IP) == "" {
			device.IP = targetIP.String()
		}
		return &device, nil
	}

	return nil, fmt.Errorf("device %s did not respond to discovery probe", ip)
}

func isTimeout(err error) bool {
	var netErr net.Error
	return errors.As(err, &netErr) && netErr.Timeout()
}
