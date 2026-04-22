package main

import (
	"embed"
	"log"

	"github.com/wailsapp/wails/v3/pkg/application"
)

//go:embed all:frontend/dist
var assets embed.FS

type wailsEventEmitter struct {
	app *application.App
}

func (w *wailsEventEmitter) Emit(eventName string, payload any) {
	if w == nil || w.app == nil {
		return
	}
	w.app.Event.Emit(eventName, payload)
}

func main() {
	backend, err := NewApp()
	if err != nil {
		log.Fatalf("failed to initialize backend service: %v", err)
	}

	app := application.New(application.Options{
		Name: "Cloud UART Manager",
		Assets: application.AssetOptions{
			Handler: application.AssetFileServerFS(assets),
		},
		Services: []application.Service{
			application.NewService(backend),
		},
	})

	backend.SetEventEmitter(&wailsEventEmitter{app: app})

	app.Window.NewWithOptions(application.WebviewWindowOptions{
		Title:  "Cloud UART Manager",
		Width:  1500,
		Height: 920,
		URL:    "/",
	})

	if err := app.Run(); err != nil {
		log.Fatalf("wails app run failed: %v", err)
	}
}
