package model

type DeviceInfo struct {
	Name     string `json:"name"`
	IP       string `json:"ip"`
	Version  string `json:"version"`
	TCP1Port int    `json:"tcp1Port"`
	TCP2Port int    `json:"tcp2Port"`
	UDPPort  int    `json:"udpPort"`
	Online   bool   `json:"online"`
}

type AppSettings struct {
	SavedDevices           []SavedDevice                  `json:"savedDevices"`
	LastAuth               map[string]AuthInfo            `json:"lastAuth"`
	QuickCommands          []QuickCommand                 `json:"quickCommands"`
	DeviceTerminalSettings []DeviceScopedTerminalSettings `json:"deviceTerminalSettings"`
	OperationLogs          []OperationLogEntry            `json:"operationLogs"`
}

type SavedDevice struct {
	Name    string `json:"name"`
	IP      string `json:"ip"`
	UDPPort int    `json:"udpPort,omitempty"`
}

type AuthInfo struct {
	User     string `json:"user"`
	Password string `json:"password"`
}

type QuickCommand struct {
	ID                string `json:"id"`
	Name              string `json:"name"`
	Content           string `json:"content"`
	Mode              string `json:"mode"`
	AppendNewline     bool   `json:"appendNewline"`
	ConfirmBeforeSend bool   `json:"confirmBeforeSend"`
	Hotkey            string `json:"hotkey,omitempty"`
	DeviceIP          string `json:"deviceIP,omitempty"`
}

type DeviceScopedTerminalSettings struct {
	DeviceIP      string `json:"deviceIP"`
	PreferredUART string `json:"preferredUART"`
	DisplayMode   string `json:"displayMode"`
	AppendNewline bool   `json:"appendNewline"`
	AutoReconnect bool   `json:"autoReconnect"`
}

type OperationLogEntry struct {
	ID        string `json:"id"`
	DeviceIP  string `json:"deviceIP"`
	Category  string `json:"category"`
	Action    string `json:"action"`
	Status    string `json:"status"`
	Message   string `json:"message"`
	CreatedAt string `json:"createdAt"`
}

func DefaultAppSettings() AppSettings {
	return AppSettings{
		SavedDevices:           []SavedDevice{},
		LastAuth:               map[string]AuthInfo{},
		QuickCommands:          []QuickCommand{},
		DeviceTerminalSettings: []DeviceScopedTerminalSettings{},
		OperationLogs:          []OperationLogEntry{},
	}
}
