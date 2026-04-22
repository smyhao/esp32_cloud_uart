package config

import (
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"sync"

	"cloud_uart_manager/internal/model"
)

const (
	appDirectoryName = "cloud-uart-manager"
	settingsFileName = "settings.json"
)

type Store struct {
	mu       sync.RWMutex
	baseDir  string
	filePath string
}

func NewStore() (*Store, error) {
	baseDir, err := appDataDir()
	if err != nil {
		return nil, err
	}
	return NewStoreWithBaseDir(baseDir), nil
}

func NewStoreWithBaseDir(baseDir string) *Store {
	return &Store{
		baseDir:  baseDir,
		filePath: filepath.Join(baseDir, settingsFileName),
	}
}

func (s *Store) Path() string {
	return s.filePath
}

func (s *Store) Load() (*model.AppSettings, error) {
	s.mu.RLock()
	defer s.mu.RUnlock()

	if err := os.MkdirAll(s.baseDir, 0o755); err != nil {
		return nil, fmt.Errorf("create config directory failed: %w", err)
	}
	_, err := os.Stat(s.filePath)
	if errors.Is(err, os.ErrNotExist) {
		defaults := model.DefaultAppSettings()
		return &defaults, nil
	}
	if err != nil {
		return nil, fmt.Errorf("stat settings file failed: %w", err)
	}

	data, err := os.ReadFile(s.filePath)
	if err != nil {
		return nil, fmt.Errorf("read settings file failed: %w", err)
	}
	if len(data) == 0 {
		defaults := model.DefaultAppSettings()
		return &defaults, nil
	}

	settings := model.DefaultAppSettings()
	if err := json.Unmarshal(data, &settings); err != nil {
		return nil, fmt.Errorf("parse settings json failed: %w", err)
	}

	if settings.LastAuth == nil {
		settings.LastAuth = map[string]model.AuthInfo{}
	}
	return &settings, nil
}

func (s *Store) Save(settings model.AppSettings) error {
	s.mu.Lock()
	defer s.mu.Unlock()

	if err := os.MkdirAll(s.baseDir, 0o755); err != nil {
		return fmt.Errorf("create config directory failed: %w", err)
	}

	if settings.LastAuth == nil {
		settings.LastAuth = map[string]model.AuthInfo{}
	}

	data, err := json.MarshalIndent(settings, "", "  ")
	if err != nil {
		return fmt.Errorf("encode settings json failed: %w", err)
	}
	if err := os.WriteFile(s.filePath, data, 0o644); err != nil {
		return fmt.Errorf("write settings json failed: %w", err)
	}
	return nil
}

func appDataDir() (string, error) {
	if appData := os.Getenv("APPDATA"); appData != "" {
		return filepath.Join(appData, appDirectoryName), nil
	}

	configDir, err := os.UserConfigDir()
	if err != nil {
		return "", fmt.Errorf("resolve user config directory failed: %w", err)
	}
	return filepath.Join(configDir, appDirectoryName), nil
}
