// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
package daemon

import (
	"syscall"
	"unsafe"
)

// 界面进程的单实例互斥体名称。UI 侧（C#）以同名互斥体保证只有一份界面，
// Daemon 侧用它判断界面是否仍在运行：托盘退出时若界面存在，就先交给界面确认。
const uiSingleInstanceMutex = `Local\CuckooInterfaceUI.SingleInstance`

const errorAlreadyExists syscall.Errno = 183

var (
	kernel32         = syscall.NewLazyDLL("kernel32.dll")
	procCreateMutexW = kernel32.NewProc("CreateMutexW")
	procCloseHandle  = kernel32.NewProc("CloseHandle")
)

// IsUIRunning 通过探测单实例互斥体判断界面进程是否存活。
// 探测本身会创建并立即关闭一个互斥体，对已存在的互斥体没有影响。
func IsUIRunning() bool {
	name, err := syscall.UTF16PtrFromString(uiSingleInstanceMutex)
	if err != nil {
		return false
	}

	handle, _, lastErr := procCreateMutexW.Call(0, 0, uintptr(unsafe.Pointer(name)))
	if handle == 0 {
		return false
	}
	defer procCloseHandle.Call(handle)

	if errno, ok := lastErr.(syscall.Errno); ok && errno == errorAlreadyExists {
		return true
	}
	return false
}
