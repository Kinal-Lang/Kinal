package main

import "time"

var origin = time.Now()

func nanos() int64 { return time.Since(origin).Nanoseconds() }
