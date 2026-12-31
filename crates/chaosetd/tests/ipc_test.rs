#[cfg(unix)]
#[test]
fn test_ipc_round_trip() {
    use std::os::unix::net::{UnixListener, UnixStream};
    use std::sync::atomic::{AtomicBool, Ordering};
    use std::sync::Arc;
    use std::thread;
    use std::time::Duration;

    use chaoset_engine::{Dictionary, UserDict};
    use chaosetd::ipc::{read_message, write_message, Request, Response};
    use chaosetd::server::{run_unix_server, ServerConfig};
    use serde_json::json;

    let socket_path = format!("/tmp/chaoset_test_{}.sock", std::process::id());
    let _ = std::fs::remove_file(&socket_path);

    let listener = UnixListener::bind(&socket_path).unwrap();

    let tsv_data = "你好\tni'hao\t9999\n实施\tshi'shi\t500\n试试\tshi'shi\t200\n";
    let mut dict = Dictionary::new();
    dict.load_tsv_str(tsv_data);
    let user_dict = Arc::new(UserDict::new::<&str>(None));

    let running = Arc::new(AtomicBool::new(true));
    let server_running = Arc::clone(&running);
    let config = ServerConfig {
        dict: Arc::new(dict),
        user_dict: Some(user_dict),
        fuzzy: false,
        traditional: false,
        shuangpin: None,
    };

    let server_handle = thread::spawn(move || {
        let _ = run_unix_server(listener, config, server_running);
    });

    thread::sleep(Duration::from_millis(50));

    let mut stream = UnixStream::connect(&socket_path).unwrap();

    // 1. Ping
    let req = Request {
        id: 1,
        method: "ping".to_string(),
        params: None,
    };
    write_message(&mut stream, &req).unwrap();
    let resp: Response = read_message(&mut stream).unwrap().unwrap();
    assert_eq!(resp.id, 1);
    assert_eq!(resp.result.unwrap(), json!("pong"));

    // 2. Input "nihao"
    let req = Request {
        id: 2,
        method: "input".to_string(),
        params: Some(json!({ "text": "nihao", "half": false })),
    };
    write_message(&mut stream, &req).unwrap();
    let resp: Response = read_message(&mut stream).unwrap().unwrap();
    assert_eq!(resp.id, 2);
    let res = resp.result.unwrap();
    assert_eq!(res["preedit"], "ni'hao");
    let cands = res["candidates"].as_array().unwrap();
    assert!(!cands.is_empty());
    assert_eq!(cands[0]["text"], "你好");

    // 3. Select 0
    let req = Request {
        id: 3,
        method: "select".to_string(),
        params: Some(json!({ "index": 0 })),
    };
    write_message(&mut stream, &req).unwrap();
    let resp: Response = read_message(&mut stream).unwrap().unwrap();
    assert_eq!(resp.id, 3);
    assert_eq!(resp.result.unwrap()["committed"], "你好");

    // 4. Punct
    let req = Request {
        id: 4,
        method: "punct".to_string(),
        params: Some(json!({ "key": ",", "half": false })),
    };
    write_message(&mut stream, &req).unwrap();
    let resp: Response = read_message(&mut stream).unwrap().unwrap();
    assert_eq!(resp.id, 4);
    assert_eq!(resp.result.unwrap()["committed"], "，");

    // 5. UserStats
    let req = Request {
        id: 5,
        method: "userStats".to_string(),
        params: None,
    };
    write_message(&mut stream, &req).unwrap();
    let resp: Response = read_message(&mut stream).unwrap().unwrap();
    assert_eq!(resp.id, 5);
    let stats = resp.result.unwrap();
    assert!(stats["words"].as_u64().unwrap() >= 1);

    // 6. UserExport
    let req = Request {
        id: 6,
        method: "userExport".to_string(),
        params: Some(json!({ "phrases_only": false, "offset": 0, "limit": 10 })),
    };
    write_message(&mut stream, &req).unwrap();
    let resp: Response = read_message(&mut stream).unwrap().unwrap();
    assert_eq!(resp.id, 6);
    let exp = resp.result.unwrap();
    assert!(exp["tsv"].as_str().unwrap().contains("你好"));

    // 7. UserDelete
    let req = Request {
        id: 7,
        method: "userDelete".to_string(),
        params: Some(json!({ "word": "你好" })),
    };
    write_message(&mut stream, &req).unwrap();
    let resp: Response = read_message(&mut stream).unwrap().unwrap();
    assert_eq!(resp.id, 7);
    assert_eq!(resp.result.unwrap()["deleted"], true);

    // 8. UserClear
    let req = Request {
        id: 8,
        method: "userClear".to_string(),
        params: None,
    };
    write_message(&mut stream, &req).unwrap();
    let resp: Response = read_message(&mut stream).unwrap().unwrap();
    assert_eq!(resp.id, 8);
    assert_eq!(resp.result.unwrap()["cleared"], true);

    // Clean up
    drop(stream);
    running.store(false, Ordering::SeqCst);
    let _ = server_handle.join();
    let _ = std::fs::remove_file(&socket_path);
}

/// `select` / `selectPrefix` 的 `index` 必须是非负整数：负数、字符串、缺失都
/// 报错且会话状态与学习记录不变；合法下标照常。
///
/// 旧实现 `as_i64().unwrap_or(0) as usize`：release 下 index=-1 回绕成 page*6-1
/// （翻到第 2 页后恰好选中第 1 页末位并学习），非整数静默选第 0 项。
#[cfg(unix)]
#[test]
fn select_rejects_invalid_index_without_touching_session() {
    use std::os::unix::net::{UnixListener, UnixStream};
    use std::sync::atomic::{AtomicBool, Ordering};
    use std::sync::Arc;
    use std::thread;
    use std::time::Duration;

    use chaoset_engine::{Dictionary, UserDict};
    use chaosetd::ipc::{read_message, write_message, Request, Response};
    use chaosetd::server::{run_unix_server, ServerConfig};
    use serde_json::json;

    let socket_path = format!("/tmp/chaoset_test_index_{}.sock", std::process::id());
    let _ = std::fs::remove_file(&socket_path);
    let listener = UnixListener::bind(&socket_path).unwrap();

    // 单音节 8 个候选（page_size=6）：翻页后第 2 页有 2 项。
    let mut dict = Dictionary::new();
    dict.load_tsv_str(
        "是	shi	900
时	shi	800
十	shi	700
事	shi	600
使	shi	500
世	shi	400
市	shi	300
式	shi	200
",
    );
    let user_dict = Arc::new(UserDict::new::<&str>(None));

    let running = Arc::new(AtomicBool::new(true));
    let server_running = Arc::clone(&running);
    let config = ServerConfig {
        dict: Arc::new(dict),
        user_dict: Some(Arc::clone(&user_dict)),
        fuzzy: false,
        traditional: false,
        shuangpin: None,
    };
    let server_handle = thread::spawn(move || {
        let _ = run_unix_server(listener, config, server_running);
    });
    thread::sleep(Duration::from_millis(50));

    let mut stream = UnixStream::connect(&socket_path).unwrap();
    let mut next_id = 0;
    let mut call = |method: &str, params: Option<serde_json::Value>| -> Response {
        next_id += 1;
        let req = Request {
            id: next_id,
            method: method.to_string(),
            params,
        };
        write_message(&mut stream, &req).unwrap();
        read_message(&mut stream).unwrap().expect("daemon 不应断开连接")
    };

    let first = call("input", Some(json!({ "text": "shi", "half": false })))
        .result
        .unwrap();
    assert_eq!(first["candidates"].as_array().unwrap().len(), 6, "首页应满 6 项");
    let second = call("nextPage", None).result.unwrap();
    assert_eq!(second["page"], 1, "应翻到第 2 页");
    let page2_first = second["candidates"][0]["text"].as_str().unwrap().to_string();
    assert_eq!(user_dict.stats().words, 0);

    // 负数 / 字符串 / 缺失：select 与 selectPrefix 都必须报错，且不产生学习记录。
    for method in ["select", "selectPrefix"] {
        for params in [json!({ "index": -1 }), json!({ "index": "1" }), json!({})] {
            let resp = call(method, Some(params.clone()));
            let err = resp
                .error
                .unwrap_or_else(|| panic!("{method} {params} 必须拒绝非法 index"));
            assert!(err.contains("index 非法"), "{method} {params} 的错误文案: {err}");
        }
    }
    assert_eq!(user_dict.stats().words, 0, "非法 index 不得产生学习记录");

    // 会话状态不变：仍在第 2 页，合法下标 0 选中的仍是第 2 页首项。
    let committed = call("select", Some(json!({ "index": 0 })))
        .result
        .unwrap()["committed"]
        .as_str()
        .unwrap()
        .to_string();
    assert_eq!(committed, page2_first);
    assert_eq!(user_dict.stats().words, 1);

    // selectPrefix 的合法下标同样正常：选中第 2 页首项并消耗整个输入。
    call("input", Some(json!({ "text": "shi", "half": false })));
    let second = call("nextPage", None).result.unwrap();
    let page2_first = second["candidates"][0]["text"].as_str().unwrap().to_string();
    let resp = call("selectPrefix", Some(json!({ "index": 0 })));
    assert_eq!(resp.result.unwrap()["committed"], page2_first);

    drop(stream);
    running.store(false, Ordering::SeqCst);
    let _ = server_handle.join();
    let _ = std::fs::remove_file(&socket_path);
}

/// Windows 命名管道并发长连接回归：监听实例数（8）不代表最大客户端连接数。
/// 模拟 29 个 TIP 实例各自建立长连接且全部保持不断开，全部仍能正常 IPC 往返，
/// 第 30 条新连接也必须立即成功（不得 ERROR_PIPE_BUSY 导致出英文无候选）。
#[cfg(windows)]
#[test]
fn test_windows_pipe_unlimited_persistent_clients() {
    use std::sync::atomic::{AtomicBool, Ordering};
    use std::sync::Arc;
    use std::thread;
    use std::time::Duration;
    use windows_sys::Win32::Storage::FileSystem::{CreateFileW, ReadFile, WriteFile, OPEN_EXISTING};

    use chaoset_engine::Dictionary;
    use chaosetd::server::{run_windows_server, ServerConfig};

    let mut dict = Dictionary::new();
    dict.load_tsv_str("你好\tni'hao\t100\n");
    let cfg = ServerConfig {
        dict: Arc::new(dict),
        user_dict: None,
        fuzzy: false,
        traditional: false,
        shuangpin: None,
    };
    let pipe_name = format!(r"\\.\pipe\chaoset-unlimit-test-{}", std::process::id());
    let wide: Vec<u16> = pipe_name.encode_utf16().chain(std::iter::once(0)).collect();
    let running = Arc::new(AtomicBool::new(true));
    let r2 = Arc::clone(&running);
    let pn2 = pipe_name.clone();
    let srv = thread::spawn(move || {
        let _ = run_windows_server(&pn2, cfg, r2);
    });
    thread::sleep(Duration::from_millis(300));

    let mut handles = Vec::new();
    for i in 0..29u32 {
        let mut connected = windows_sys::Win32::Foundation::INVALID_HANDLE_VALUE;
        for _ in 0..20 {
            let h = unsafe {
                CreateFileW(
                    wide.as_ptr(),
                    windows_sys::Win32::Foundation::GENERIC_READ
                        | windows_sys::Win32::Foundation::GENERIC_WRITE,
                    0,
                    std::ptr::null(),
                    OPEN_EXISTING,
                    0,
                    0,
                )
            };
            if h != windows_sys::Win32::Foundation::INVALID_HANDLE_VALUE {
                connected = h;
                break;
            }
            thread::sleep(Duration::from_millis(25));
        }
        assert!(
            connected != windows_sys::Win32::Foundation::INVALID_HANDLE_VALUE,
            "第 {i} 个客户端连接管道失败（监听池名额被长连接耗尽）"
        );

        // 直接用裸句柄做一次 ping 帧往返，验证连接确实在服务线程上活着。
        let body = br#"{"id":1,"method":"ping","params":{}}"#;
        let mut req = Vec::with_capacity(4 + body.len());
        req.extend_from_slice(&(body.len() as u32).to_be_bytes());
        req.extend_from_slice(body);
        let mut written = 0u32;
        let ok_w = unsafe { WriteFile(connected, req.as_ptr(), req.len() as u32, &mut written, std::ptr::null_mut()) };
        assert_ne!(ok_w, 0, "第 {i} 个客户端写请求失败");
        assert_eq!(written as usize, req.len());

        let mut head = [0u8; 4];
        let mut read_n = 0u32;
        let ok_r = unsafe { ReadFile(connected, head.as_mut_ptr(), 4, &mut read_n, std::ptr::null_mut()) };
        assert_ne!(ok_r, 0, "第 {i} 个客户端读响应头失败");
        let len = u32::from_be_bytes(head) as usize;
        let mut resp = vec![0u8; len];
        let ok_b = unsafe { ReadFile(connected, resp.as_mut_ptr(), len as u32, &mut read_n, std::ptr::null_mut()) };
        assert_ne!(ok_b, 0, "第 {i} 个客户端读响应体失败");
        assert!(String::from_utf8_lossy(&resp).contains("pong"), "第 {i} 个响应非 pong: {:?}", resp);

        handles.push(connected); // 保持连接不关闭！
    }

    for h in handles {
        unsafe { windows_sys::Win32::Foundation::CloseHandle(h) };
    }
    running.store(false, Ordering::SeqCst);
    let _ = srv.join();
}
