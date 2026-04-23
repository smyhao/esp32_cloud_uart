package main

import (
	"encoding/hex"
	"errors"
	"fmt"
	"strings"
	"sync"
	"time"

	"cloud_uart_manager/internal/config"
	"cloud_uart_manager/internal/discovery"
	"cloud_uart_manager/internal/management"
	"cloud_uart_manager/internal/model"
	"cloud_uart_manager/internal/terminal"
)

type EventEmitter interface {
	Emit(eventName string, payload any)
}

type noopEmitter struct{}

func (n noopEmitter) Emit(_ string, _ any) {}

type terminalEventPayload struct {
	DeviceIP  string `json:"deviceIP"`
	RawHex    string `json:"rawHex"`
	ASCIIText string `json:"asciiText"`
	At        string `json:"at"`
}

type App struct {
	mu sync.Mutex

	discoveryScanner *discovery.Scanner
	terminalClient   *terminal.Client
	settingsStore    *config.Store
	eventEmitter     EventEmitter

	connectedDeviceIP string
	connectedPort     int
}

func NewApp() (*App, error) {
	store, err := config.NewStore()
	if err != nil {
		return nil, err
	}
	return NewAppWithStore(store), nil
}

func NewAppWithStore(store *config.Store) *App {
	return &App{
		discoveryScanner: discovery.NewScanner(discovery.DefaultUDPPort),
		terminalClient:   terminal.NewClient(),
		settingsStore:    store,
		eventEmitter:     noopEmitter{},
	}
}

func (a *App) SetEventEmitter(emitter EventEmitter) {
	if emitter == nil {
		a.eventEmitter = noopEmitter{}
		return
	}
	a.eventEmitter = emitter
}

func (a *App) ScanDevices(timeoutMs int) ([]model.DeviceInfo, error) {
	timeout := time.Duration(timeoutMs) * time.Millisecond
	if timeout <= 0 {
		timeout = 2 * time.Second
	}
	return a.discoveryScanner.Scan(timeout)
}

func (a *App) AddDevice(ip string, udpPort int) (*model.DeviceInfo, error) {
	targetIP := strings.TrimSpace(ip)
	if targetIP == "" {
		return nil, errors.New("device IP is required")
	}

	probePort := udpPort
	if probePort <= 0 || probePort > 65535 {
		probePort = discovery.DefaultUDPPort
	}

	scanner := a.discoveryScanner
	if scanner == nil || scanner.UDPPort != probePort {
		scanner = discovery.NewScanner(probePort)
	}

	device, err := scanner.Probe(targetIP, 2*time.Second)
	if err != nil {
		return nil, err
	}
	if device.UDPPort <= 0 {
		device.UDPPort = probePort
	}
	return device, nil
}

func (a *App) AuthDevice(deviceIP string, udpPort int, user, pass string) (string, error) {
	client := management.NewClient(2*time.Second, udpPort)
	return client.Auth(deviceIP, user, pass)
}

func (a *App) GetConfig(deviceIP string, udpPort int, token string) (map[string]string, error) {
	client := management.NewClient(3*time.Second, udpPort)
	return client.GetConfig(deviceIP, token)
}

func (a *App) SetConfig(deviceIP string, udpPort int, token, key, value string) error {
	client := management.NewClient(2*time.Second, udpPort)
	return client.SetConfig(deviceIP, token, key, value)
}

func (a *App) SaveConfig(deviceIP string, udpPort int, token string) error {
	client := management.NewClient(2*time.Second, udpPort)
	return client.SaveConfig(deviceIP, token)
}

func (a *App) RebootDevice(deviceIP string, udpPort int, token string) error {
	client := management.NewClient(2*time.Second, udpPort)
	return client.RebootDevice(deviceIP, token)
}

func (a *App) TriggerOTA(deviceIP string, udpPort int, token, url string) error {
	client := management.NewClient(2*time.Second, udpPort)
	return client.TriggerOTA(deviceIP, token, url)
}

func (a *App) ConnectTerminal(deviceIP string, port int) error {
	a.mu.Lock()
	defer a.mu.Unlock()

	if strings.TrimSpace(deviceIP) == "" {
		return errors.New("device IP is required")
	}
	if port <= 0 {
		return errors.New("terminal port must be a positive integer")
	}
	if a.terminalClient.IsConnected() {
		_ = a.terminalClient.Disconnect()
	}

	if err := a.terminalClient.Connect(
		deviceIP,
		port,
		func(data []byte) {
			a.eventEmitter.Emit("terminal:data", terminalEventPayload{
				DeviceIP:  deviceIP,
				RawHex:    strings.ToUpper(hex.EncodeToString(data)),
				ASCIIText: printableASCII(data),
				At:        time.Now().Format(time.RFC3339),
			})
		},
		func(err error) {
			a.eventEmitter.Emit("terminal:disconnected", map[string]any{
				"deviceIP": deviceIP,
				"error":    err.Error(),
			})
		},
	); err != nil {
		return err
	}

	a.connectedDeviceIP = deviceIP
	a.connectedPort = port
	a.eventEmitter.Emit("terminal:connected", map[string]any{
		"deviceIP": deviceIP,
		"port":     port,
	})
	return nil
}

func (a *App) DisconnectTerminal() error {
	a.mu.Lock()
	defer a.mu.Unlock()

	if err := a.terminalClient.Disconnect(); err != nil {
		return err
	}
	deviceIP := a.connectedDeviceIP
	a.connectedDeviceIP = ""
	a.connectedPort = 0
	a.eventEmitter.Emit("terminal:disconnected", map[string]any{
		"deviceIP": deviceIP,
		"error":    "",
	})
	return nil
}

func (a *App) SendData(data []byte) error {
	return a.terminalClient.Send(data)
}

func (a *App) LoadSettings() (*model.AppSettings, error) {
	return a.settingsStore.Load()
}

func (a *App) SaveSettings(settings model.AppSettings) error {
	return a.settingsStore.Save(settings)
}

func (a *App) SettingsPath() string {
	return a.settingsStore.Path()
}

// ServiceShutdown is called by Wails during app shutdown.
func (a *App) ServiceShutdown() error {
	return a.terminalClient.Disconnect()
}

func printableASCII(data []byte) string {
	if len(data) == 0 {
		return ""
	}
	var b strings.Builder
	b.Grow(len(data))
	for _, ch := range data {
		if ch == '\n' || ch == '\r' || ch == '\t' || (ch >= 32 && ch <= 126) {
			b.WriteByte(ch)
			continue
		}
		b.WriteString(fmt.Sprintf("\\x%02X", ch))
	}
	return b.String()
}
