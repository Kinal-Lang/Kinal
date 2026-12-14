package main

import (
	"syscall"
	"unsafe"
)

// Short loopback requests can finish within one Windows system timer tick.
var kernel = syscall.NewLazyDLL("kernel32.dll")
var counter = kernel.NewProc("QueryPerformanceCounter")
var frequency = query(kernel.NewProc("QueryPerformanceFrequency"))
var origin = query(counter)

func query(proc *syscall.LazyProc) int64 {
	var v int64
	ok, _, err := proc.Call(uintptr(unsafe.Pointer(&v)))
	if ok == 0 {
		panic(err)
	}
	return v
}

func nanos() int64 {
	ticks := query(counter) - origin
	return ticks/frequency*1e9 + ticks%frequency*1e9/frequency
}
