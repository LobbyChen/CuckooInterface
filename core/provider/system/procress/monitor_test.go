package procress

import (
	"CuckooInterface/core/logger"
	"fmt"
	"testing"
)

func TestProcessMonitor_Lifecycle(t *testing.T) {
	// Initialize a real logger for the test to avoid nil pointer panics
	l := logger.Init(logger.LoggerConfig{
		Level:         "info",
		LogDir:        "./test_logs",
		MaxSize:       1,
		MaxBackups:    1,
		MaxAge:        1,
		Compress:      false,
		ConsoleOutput: false,
	})
	defer l.Close()

	pm := newProcessMonitor()

	// Test InjectAPI
	mockEmit := func(eventName, payload string) {
		if eventName != "system.process.down" {
			t.Errorf("Expected event name system.process.down, got %s", eventName)
		}
	}
	pm.InjectAPI(mockEmit, l)

	if pm.Emit == nil {
		t.Error("Emit function was not injected")
	}
	if pm.logger == nil {
		t.Error("Logger was not injected")
	}

	// Test GetMeta
	id, events := pm.GetMeta()
	fmt.Printf("ID: %s, Events: %v\n", id, events) // Added for debugging
	if id != "system.procressMonitor" {
		t.Errorf("Expected providerID system.procressMonitor, got %s", id)
	}
	if len(events) != 2 {
		t.Errorf("Expected 2 events, got %d", len(events))
	}

	// Test SetNewProcessMonitor
	err := pm.SetNewProcessMonitor("test_process")
	if err != nil {
		t.Errorf("SetNewProcessMonitor failed: %v", err)
	}

	if len(pm.processNames) != 1 || pm.processNames[0] != "test_process" {
		t.Errorf("Process name not correctly added. Got: %v", pm.processNames)
	}

	// Test RemoveMonitor
	err = pm.RemoveMonitor("test_process")
	if err != nil {
		t.Errorf("RemoveMonitor failed: %v", err)
	}

	if len(pm.processNames) != 0 {
		t.Errorf("Process name was not removed. Got: %v", pm.processNames)
	}

	// Test StartService and StopService
	pm.StartService()
	pm.StopService()
}
