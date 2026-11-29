package procress

import (
	"fmt"
	"strings"
	"sync"

	"CuckooInterface/core/logger"
	"github.com/go-ole/go-ole"
	"github.com/go-ole/go-ole/oleutil"
)

// 进程监控事件

// 内部事件源标识
const providerID = "system.procressMonitor"

// 内部事件源提供的事件列表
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
	// InternalEvent 接口相关
	Emit   func(eventName, payload string)
	logger *logger.Logger
}

// NewProcessMonitor 创建新的进程监控实例
func NewProcessMonitor() *processMonitor {
	return newProcessMonitor()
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

// InjectAPI 注入内部事件源所需的 API
func (pm *processMonitor) InjectAPI(emit func(eventName, payload string), log *logger.Logger) {
	pm.Emit = emit
	pm.logger = log
}

// StartService 启动监控服务
func (pm *processMonitor) StartService() {
	if pm.logger != nil {
		pm.logger.Info("Starting process monitor service...")
	}
}

// GetMeta 返回监控组件的元数据
func (pm *processMonitor) GetMeta() (id string, eventList []string) {
	return providerID, events
}

// StopService 停止监控服务
func (pm *processMonitor) StopService() {
	if pm.logger != nil {
		pm.logger.Info("Stopping process monitor service...")
	}
	pm.mu.Lock()
	defer pm.mu.Unlock()
	for _, ch := range pm.cancelChans {
		close(ch)
	}
	pm.cancelChans = make(map[string]chan struct{})
}

// SetNewProcessMonitor 注册新的监控进程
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

// GetAllProcesses 获取当前所有正在监控的进程
func (pm *processMonitor) GetAllProcesses() ([]string, error) {
	pm.mu.Lock()
	defer pm.mu.Unlock()

	out := make([]string, len(pm.processNames))
	copy(out, pm.processNames)
	return out, nil
}

// RemoveMonitor 从监控列表中移除进程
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
			if pm.logger != nil {
				pm.logger.Errorf("[WMI] create locator failed for %s: %v", img, err)
			}
			return
		}
		wmi, err := unknown.QueryInterface(ole.IID_IDispatch)
		if err != nil {
			if pm.logger != nil {
				pm.logger.Errorf("[WMI] query interface failed for %s: %v", img, err)
			}
			return
		}
		defer wmi.Release()

		serviceRaw, err := oleutil.CallMethod(wmi, "ConnectServer", ".", "root\\cimv2")
		if err != nil {
			if pm.logger != nil {
				pm.logger.Errorf("[WMI] connect failed for %s: %v", img, err)
			}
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
			if pm.logger != nil {
				pm.logger.Errorf("[WMI] query failed for %s: %v", img, err)
			}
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

			if pm.logger != nil {
				pm.logger.Infof("[EXIT] Image: %s, PID: %v", img, pid)
			}

			if pm.Emit != nil {
				pm.Emit("system.process.down", fmt.Sprintf(`{"image": "%s", "pid": %v}`, img, pid))
			}

			tDisp.Release()
			item.Release()
		}
	}(imageName, cancel)
}
