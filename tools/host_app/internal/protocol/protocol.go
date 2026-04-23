package protocol

import (
	"errors"
	"fmt"
	"sort"
	"strconv"
	"strings"

	"cloud_uart_manager/internal/model"
)

const (
	defaultUDPPort = 9090

	DiscoveryRequest = "CLOUD_UART_DISCOVER"
	DiscoveryReply   = "CLOUD_UART_RESPONSE"

	AuthRequest = "CLOUD_UART_AUTH"
	AuthOK      = "CLOUD_UART_AUTH_OK"
	AuthFail    = "CLOUD_UART_AUTH_FAIL"

	ConfigGet = "CLOUD_UART_CONFIG_GET"
	ConfigSet = "CLOUD_UART_CONFIG_SET"

	SaveRequest   = "CLOUD_UART_SAVE"
	RebootRequest = "CLOUD_UART_REBOOT"
	OTARequest    = "CLOUD_UART_OTA"

	OK         = "CLOUD_UART_OK"
	Fail       = "CLOUD_UART_FAIL"
	OTAStarting = "CLOUD_UART_OTA_STARTING"
)

var (
	ErrInvalidMessage = errors.New("invalid cloud uart message")
	ErrAuthFailed     = errors.New("authentication failed")
	ErrCommandFailed  = errors.New("device command failed")
)

func BuildMessage(command string, fields map[string]string) string {
	if len(fields) == 0 {
		return command
	}

	keys := make([]string, 0, len(fields))
	for k := range fields {
		keys = append(keys, k)
	}
	sort.Strings(keys)

	parts := []string{command}
	for _, k := range keys {
		parts = append(parts, fmt.Sprintf("%s=%s", k, fields[k]))
	}
	return strings.Join(parts, "|")
}

func ParseMessage(message string) (string, map[string]string, error) {
	trimmed := strings.TrimSpace(message)
	if trimmed == "" {
		return "", nil, ErrInvalidMessage
	}

	parts := strings.Split(trimmed, "|")
	command := strings.TrimSpace(parts[0])
	if command == "" {
		return "", nil, ErrInvalidMessage
	}

	fields := map[string]string{}
	for _, raw := range parts[1:] {
		raw = strings.TrimSpace(raw)
		if raw == "" {
			continue
		}
		kv := strings.SplitN(raw, "=", 2)
		if len(kv) != 2 {
			continue
		}
		fields[strings.TrimSpace(kv[0])] = strings.TrimSpace(kv[1])
	}

	return command, fields, nil
}

func ParseDiscoveryResponse(message string) (model.DeviceInfo, error) {
	command, fields, err := ParseMessage(message)
	if err != nil {
		return model.DeviceInfo{}, err
	}
	if command != DiscoveryReply {
		return model.DeviceInfo{}, fmt.Errorf("%w: expected %q, got %q", ErrInvalidMessage, DiscoveryReply, command)
	}

	tcp1, err := parseIntField(fields, "tcp1")
	if err != nil {
		return model.DeviceInfo{}, err
	}
	tcp2, err := parseIntField(fields, "tcp2")
	if err != nil {
		return model.DeviceInfo{}, err
	}
	udpPort, err := parseOptionalIntField(fields, "udp", defaultUDPPort)
	if err != nil {
		udpPort, err = parseOptionalIntField(fields, "udp_port", defaultUDPPort)
		if err != nil {
			return model.DeviceInfo{}, err
		}
	}

	onlineValue := strings.TrimSpace(fields["online"])
	online := onlineValue == "1" || strings.EqualFold(onlineValue, "true")

	return model.DeviceInfo{
		Name:     fields["name"],
		IP:       fields["ip"],
		Version:  fields["ver"],
		TCP1Port: tcp1,
		TCP2Port: tcp2,
		UDPPort:  udpPort,
		Online:   online,
	}, nil
}

func parseIntField(fields map[string]string, key string) (int, error) {
	value := strings.TrimSpace(fields[key])
	if value == "" {
		return 0, fmt.Errorf("%w: missing field %q", ErrInvalidMessage, key)
	}
	num, err := strconv.Atoi(value)
	if err != nil {
		return 0, fmt.Errorf("%w: invalid int field %q", ErrInvalidMessage, key)
	}
	return num, nil
}

func parseOptionalIntField(fields map[string]string, key string, fallback int) (int, error) {
	value := strings.TrimSpace(fields[key])
	if value == "" {
		return fallback, nil
	}
	num, err := strconv.Atoi(value)
	if err != nil {
		return 0, fmt.Errorf("%w: invalid int field %q", ErrInvalidMessage, key)
	}
	return num, nil
}
