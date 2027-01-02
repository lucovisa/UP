package main

import "C"
import (
    "sync"
    "io"
    "net/http"
    "net/netip"
    "net/url"
    "strconv"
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
func UPFetch(raw *C.char, output *C.char, limit C.int, metadata *C.char) C.int {
    client := http.Client{
        Transport: &http.Transport{DisableKeepAlives:true, MaxResponseHeaderBytes:65536},
        Timeout: 20*time.Second,
        CheckRedirect: func(req *http.Request, via []*http.Request) error {
            if len(via)>4 || req.URL.Scheme!="https" || req.URL.User!=nil ||
                !strings.EqualFold(req.URL.Host,via[0].URL.Host) {
                return http.ErrUseLastResponse
            }
            req.Header.Del("Referer")
            return nil
        },
    }
    req, err := http.NewRequest("GET", C.GoString(raw), nil)
    if err!=nil || req.URL.Scheme!="https" || req.URL.User!=nil || req.URL.Hostname()=="" {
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
    if metadata != nil {
        fields := []string{resp.Header.Get("Profile-Title"), resp.Header.Get("Subscription-Userinfo"),
            resp.Header.Get("Announce"), resp.Header.Get("Profile-Update-Interval")}
        encoded := strings.Join(fields, "\x01")
        if len(encoded) < 12288 {
            copy(unsafe.Slice((*byte)(unsafe.Pointer(metadata)),12288),encoded)
        }
    }
    copy(unsafe.Slice((*byte)(unsafe.Pointer(output)),int(limit)),body)
    return C.int(len(body))
}

//export UPCheckIP
func UPCheckIP(port C.int, password *C.char, output *C.char) C.int {
    transport := &http.Transport{DisableKeepAlives:true, DisableCompression:true}
    if port != 0 {
        if port < 1024 || port > 65535 {
            return 0
        }
        proxy := &url.URL{Scheme:"socks5", Host:"127.0.0.1:"+strconv.Itoa(int(port))}
        if pass := C.GoString(password); pass != "" {
            if len(pass) != 32 {
                return 0
            }
            proxy.User = url.UserPassword("up", pass)
        }
        transport.Proxy = http.ProxyURL(proxy)
    }
    timeout := 12*time.Second
    if port == 0 {
        timeout = 4*time.Second
    }
    client := http.Client{
        Transport: transport,
        Timeout: timeout,
        CheckRedirect: func(*http.Request, []*http.Request) error {return http.ErrUseLastResponse},
    }
    resp, err := client.Get("https://api.ipify.org/")
    if err != nil {
        return 0
    }
    defer resp.Body.Close()
    if resp.StatusCode != 200 {
        return 0
    }
    body, err := io.ReadAll(io.LimitReader(resp.Body,33))
    if err != nil || len(body)>32 {
        return 0
    }
    addr, err := netip.ParseAddr(strings.TrimSpace(string(body)))
    if err != nil || !addr.Is4() || !addr.IsGlobalUnicast() || addr.IsPrivate() {
        return 0
    }
    return C.int(copy(unsafe.Slice((*byte)(unsafe.Pointer(output)),16),addr.String()))
}

func main() {}
