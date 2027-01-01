package main

import "C"
import (
    "sync"
    "io"
    "net/http"
    "strings"
    "time"
    "unsafe"
    "github.com/xtls/xray-core/core"
    _ "github.com/xtls/xray-core/main/distro/all"
)

var lock sync.Mutex
var instance *core.Instance

//export UPStart
func UPStart(raw *C.char) (result C.int) {
    lock.Lock()
    defer lock.Unlock()
    defer func() {
        if recover() != nil {
            result = 0
        }
    }()
    if instance != nil {
        return 0
    }
    app, err := core.StartInstance("json", []byte(C.GoString(raw)))
    if err != nil {
        return 0
    }
    instance = app
    return 1
}

//export UPStop
func UPStop() {
    lock.Lock()
    defer lock.Unlock()
    if instance != nil {
        instance.Close()
        instance = nil
    }
}

//export UPFetch
func UPFetch(raw *C.char, output *C.char, limit C.int) C.int {
    client := http.Client{
        Timeout: 20*time.Second,
        CheckRedirect: func(req *http.Request, via []*http.Request) error {
            if len(via)>4 || req.URL.Scheme!="https" || req.URL.User!=nil ||
                !strings.EqualFold(req.URL.Host,via[0].URL.Host) {
                return http.ErrUseLastResponse
            }
            return nil
        },
    }
    req, err := http.NewRequest("GET", C.GoString(raw), nil)
    if err!=nil || req.URL.Scheme!="https" || req.URL.User!=nil {
        return 0
    }
    resp, err := client.Do(req)
    if err!=nil {
        return 0
    }
    defer resp.Body.Close()
    if resp.StatusCode==404 && req.URL.String()=="https://api.github.com/repos/lucovisa/UP/releases/latest" {
        return C.int(copy(unsafe.Slice((*byte)(unsafe.Pointer(output)),int(limit)),[]byte(`{"up_no_release":true}`)))
    }
    if resp.StatusCode!=200 {
        return 0
    }
    body, err := io.ReadAll(io.LimitReader(resp.Body,int64(limit)+1))
    if err!=nil || len(body)>int(limit) {
        return 0
    }
    copy(unsafe.Slice((*byte)(unsafe.Pointer(output)),int(limit)),body)
    return C.int(len(body))
}

func main() {}
