package procress

import (
	"fmt"
	"strings"
	"sync"

	"github.com/go-ole/go-ole"
	"github.com/go-ole/go-ole/oleutil"
)

// 进程监控事件

// 内部事件源标识
const providerID = "system.procressMonitor"

var events = []string{
	"system.process.down",
	"system.process.up",
}

type configBroad struct {
	SetNewProcessMonitor func(string) error
	GetAllProcesses      func() ([]string, error)
	RemoveMonitor        func(string) error
}

type processMonitor struct {
	mu           sync.Mutex
	processNames []string
	cancelChans  map[string]chan struct{}
	broadcaster  *configBroad
	wmiInited    bool
}

func newProcessMonitor() *processMonitor {
	pm := &processMonitor{
		cancelChans: make(map[string]chan struct{}),
	}
	pm.broadcaster = &configBroad{
		SetNewProcessMonitor: pm.SetNewProcessMonitor,
		GetAllProcesses:      pm.GetAllProcesses,
		RemoveMonitor:        pm.RemoveMonitor,
	}
	return pm
}

func (pm *processMonitor) SetNewProcessMonitor(name string) error {
	pm.mu.Lock()
	defer pm.mu.Unlock()

	name = strings.ToLower(strings.TrimSpace(name))
	if name == "" {
		return fmt.Errorf("empty process name")
	}

	for _, n := range pm.processNames {
		if n == name {
			return nil // already monitored
		}
	}

	pm.processNames = append(pm.processNames, name)
	pm.startWMIWatcher(name)
	return nil
}

func (pm *processMonitor) GetAllProcesses() ([]string, error) {
	pm.mu.Lock()
	defer pm.mu.Unlock()

	out := make([]string, len(pm.processNames))
	copy(out, pm.processNames)
	return out, nil
}

func (pm *processMonitor) RemoveMonitor(name string) error {
	pm.mu.Lock()
	defer pm.mu.Unlock()

	name = strings.ToLower(strings.TrimSpace(name))
	idx := -1
	for i, n := range pm.processNames {
		if n == name {
			idx = i
			break
		}
	}
	if idx == -1 {
		return fmt.Errorf("not found: %s", name)
	}

	pm.processNames = append(pm.processNames[:idx], pm.processNames[idx+1:]...)

	if ch, ok := pm.cancelChans[name]; ok {
		close(ch)
		delete(pm.cancelChans, name)
	}
	return nil
}

// startWMIWatcher must be called with pm.mu held.
// Each image gets its own WMI event query goroutine.
func (pm *processMonitor) startWMIWatcher(imageName string) {
	if !pm.wmiInited {
		ole.CoInitialize(0)
		pm.wmiInited = true
	}

	cancel := make(chan struct{})
	pm.cancelChans[imageName] = cancel

	go func(img string, done <-chan struct{}) {
		unknown, err := oleutil.CreateObject("WbemScripting.SWbemLocator")
		if err != nil {
			fmt.Printf("[WMI] create locator failed for %s: %v\n", img, err)
			return
		}
		wmi, err := unknown.QueryInterface(ole.IID_IDispatch)
		if err != nil {
			fmt.Printf("[WMI] query interface failed for %s: %v\n", img, err)
			return
		}
		defer wmi.Release()

		serviceRaw, err := oleutil.CallMethod(wmi, "ConnectServer", ".", "root\\cimv2")
		if err != nil {
			fmt.Printf("[WMI] connect failed for %s: %v\n", img, err)
			return
		}
		server := serviceRaw.ToIDispatch()
		defer server.Release()

		query := fmt.Sprintf(
			"SELECT * FROM __InstanceDeletionEvent WITHIN 1 WHERE TargetInstance ISA 'Win32_Process' AND TargetInstance.Name = '%s'",
			img,
		)
		resultRaw, err := oleutil.CallMethod(server, "ExecNotificationQuery", query)
		if err != nil {
			fmt.Printf("[WMI] query failed for %s: %v\n", img, err)
			return
		}
		enum := resultRaw.ToIDispatch()
		defer enum.Release()

		for {
			select {
			case <-done:
				return
			default:
			}

			// NextEvent with 2s timeout so we can check cancel channel periodically
			itemRaw, err := oleutil.CallMethod(enum, "NextEvent", int32(2000))
			if err != nil {
				continue // timeout or transient error, retry
			}

			item := itemRaw.ToIDispatch()
			targetRaw, _ := oleutil.GetProperty(item, "TargetInstance")
			tDisp := targetRaw.ToIDispatch()

			pidRaw, _ := oleutil.GetProperty(tDisp, "ProcessId")
			pid := pidRaw.Value()

			fmt.Printf("[EXIT] Image: %s, PID: %v\n", img, pid)

			tDisp.Release()
			item.Release()
		}
	}(imageName, cancel)
}
