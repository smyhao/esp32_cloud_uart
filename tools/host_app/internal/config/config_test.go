package config

import (
	"path/filepath"
	"testing"

	"cloud_uart_manager/internal/model"
)

func TestStoreLoadSave(t *testing.T) {
	tmpDir := t.TempDir()
	store := NewStoreWithBaseDir(filepath.Join(tmpDir, "app"))

	initial, err := store.Load()
	if err != nil {
		t.Fatalf("Load() initial error = %v", err)
	}
	if initial == nil {
		t.Fatalf("Load() initial returned nil settings")
	}

	data := model.DefaultAppSettings()
	data.SavedDevices = append(data.SavedDevices, model.SavedDevice{Name: "device-a", IP: "192.168.1.2"})
	if err := store.Save(data); err != nil {
		t.Fatalf("Save() error = %v", err)
	}

	loaded, err := store.Load()
	if err != nil {
		t.Fatalf("Load() after save error = %v", err)
	}
	if len(loaded.SavedDevices) != 1 {
		t.Fatalf("expected 1 saved device, got %d", len(loaded.SavedDevices))
	}
	if loaded.SavedDevices[0].IP != "192.168.1.2" {
		t.Fatalf("unexpected saved device IP: %s", loaded.SavedDevices[0].IP)
	}
}
