//! Windows comparison host. Deliberately separate entry, no installed-profile fallback.
#![allow(dead_code)]
#[cfg(feature = "baseline")]
#[path = "src/assistant.rs"]
mod assistant;
#[cfg(feature = "baseline")]
#[path = "src/domain.rs"]
mod domain;
#[cfg(feature = "baseline")]
#[path = "src/reviews.rs"]
mod reviews;
#[cfg(feature = "baseline")]
#[path = "src/store.rs"]
mod store;
#[cfg(feature = "baseline")]
#[path = "src/unfinished.rs"]
mod unfinished;

use anyhow::{ensure, Result};
use serde_json::json;
use std::{
    io::{self, BufRead, Write},
    sync::Mutex,
};
use tauri::{
    menu::{CheckMenuItem, Menu, MenuItem},
    tray::TrayIconBuilder,
    AppHandle, Emitter, Manager, WebviewUrl, WebviewWindow, WebviewWindowBuilder,
};
#[cfg(feature = "baseline")]
use {anyhow::bail, serde_json::Value};

#[cfg(feature = "baseline")]
struct Engine(rusqlite::Connection, std::fs::File);
#[cfg(feature = "baseline")]
impl Engine {
    fn new() -> Result<Self> {
        let guard = assistant::owner(std::path::Path::new("."))?;
        let mut c = store::open(std::path::Path::new("questhud.sqlite"))?;
        let rev = store::revision(&c)?;
        store::apply(
            &mut c,
            store::Request {
                op: store::uid(),
                rev,
                action: store::Action::Recover,
            },
            store::now(),
        )?;
        Ok(Self(c, guard))
    }
    fn call(&mut self, line: &str) -> Result<String> {
        let q: Value = serde_json::from_str(line)?;
        Ok(match q["cmd"].as_str() {
            Some("load") => serde_json::to_string(&store::snapshot(&self.0)?)?,
            Some("dispatch") => serde_json::to_string(&store::apply(
                &mut self.0,
                serde_json::from_value(q)?,
                store::now(),
            )?)?,
            Some("tasks" | "detail") => {
                let mut v = assistant::query(&self.0, &q, store::now())?;
                v["version"] = json!(env!("CARGO_PKG_VERSION"));
                v["protocol"] = json!(1);
                v.to_string()
            }
            _ => bail!("unsupported lab command"),
        })
    }
}
#[cfg(not(feature = "baseline"))]
struct Engine(
    std::process::Child,
    io::BufReader<std::process::ChildStdout>,
);
#[cfg(not(feature = "baseline"))]
impl Engine {
    fn new() -> Result<Self> {
        use std::{
            os::windows::process::CommandExt,
            process::{Command, Stdio},
        };
        let exe = std::env::current_exe()?.with_file_name("core.exe");
        let mut p = Command::new(exe)
            .env_remove("QH_NATIVE")
            .creation_flags(0x08000000)
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            .spawn()?;
        let out = io::BufReader::new(p.stdout.take().unwrap());
        let mut engine = Self(p, out);
        ensure!(
            engine.call(r#"{"cmd":"ready"}"#)? == "ready",
            "Blood startup failed"
        );
        Ok(engine)
    }
    fn call(&mut self, line: &str) -> Result<String> {
        ensure!(
            !line.contains(['\n', '\r']) && line.len() < 1048576,
            "bad frame"
        );
        let stdin = self.0.stdin.as_mut().unwrap();
        writeln!(stdin, "{line}")?;
        stdin.flush()?;
        let mut r = String::new();
        ensure!(self.1.read_line(&mut r)? > 0, "Blood exited");
        Ok(r.trim_end().to_owned())
    }
}
#[cfg(not(feature = "baseline"))]
impl Drop for Engine {
    fn drop(&mut self) {
        drop(self.0.stdin.take());
        let _ = self.0.wait();
    }
}
fn widget(app: &AppHandle, pass: bool) -> tauri::Result<()> {
    let w = app.get_webview_window("widget").unwrap();
    w.set_ignore_cursor_events(pass)?;
    w.show()?;
    app.state::<CheckMenuItem<tauri::Wry>>().set_checked(pass)
}
#[tauri::command]
fn packet(
    w: WebviewWindow,
    line: String,
    engine: tauri::State<'_, Mutex<Engine>>,
) -> Result<(), String> {
    let app = w.app_handle();
    let fail = |e: tauri::Error| e.to_string();
    if line.starts_with('!') {
        match line.as_str() {
            "!quit" => app.exit(0),
            "!drag" => w.start_dragging().map_err(fail)?,
            "!hide" => w.hide().map_err(fail)?,
            "!pass" => widget(app, true).map_err(fail)?,
            "!unlock" => widget(app, false).map_err(fail)?,
            "!ready" => {
                std::fs::write(format!("{}.ready", w.label()), "ok").map_err(|e| e.to_string())?
            }
            l if l.starts_with("!ack") => app.emit_to("main", "frame", l).map_err(fail)?,
            l if l.starts_with("!metrics") => {
                std::fs::write("metrics.json", &l[8..]).map_err(|e| e.to_string())?
            }
            _ => return Err("unknown control".into()),
        }
        return Ok(());
    }
    let mut e = engine.lock().map_err(|_| "lock failed")?;
    let out = e
        .call(&line)
        .unwrap_or_else(|e| json!({"error":e.to_string()}).to_string());
    w.emit_to(w.label(), "frame", format!("R{out}"))
        .map_err(fail)?;
    if line.starts_with("{\"cmd\":\"dispatch\"") {
        let other = if w.label() == "main" {
            "widget"
        } else {
            "main"
        };
        app.emit_to(other, "frame", format!("E{out}"))
            .map_err(fail)?;
    }
    Ok(())
}
fn main() -> Result<()> {
    let dir = std::env::current_dir()?.canonicalize()?;
    ensure!(
        dir.to_string_lossy().contains("\\artifacts\\runs\\")
            && dir.join(".questhud-lab").is_file(),
        "disposable lab profile required"
    );
    if std::env::args().nth(1).as_deref() == Some("--questhud-json") {
        #[cfg(not(feature = "baseline"))]
        {
            let status =
                std::process::Command::new(std::env::current_exe()?.with_file_name("core.exe"))
                    .arg("--questhud-json")
                    .env_remove("QH_NATIVE")
                    .status()?;
            ensure!(status.success(), "Blood query failed");
        }
        #[cfg(feature = "baseline")]
        {
            let q: Value = serde_json::from_reader(io::stdin().lock())?;
            ensure!(
                matches!(q["cmd"].as_str(), Some("tasks" | "detail")),
                "read-only lab"
            );
            let mut out = assistant::run(&dir, q)?;
            out["protocol"] = json!(1);
            out["version"] = json!(env!("CARGO_PKG_VERSION"));
            println!("{out}");
        }
        return Ok(());
    }
    let mut engine = Engine::new()?;
    if std::env::args().nth(1).is_some_and(|s| s == "--pipe") {
        for line in io::stdin().lock().lines() {
            let out = engine
                .call(&line?)
                .unwrap_or_else(|e| json!({"error":e.to_string()}).to_string());
            println!("{out}");
            io::stdout().flush()?;
        }
        return Ok(());
    }
    tauri::Builder::default()
        .manage(Mutex::new(engine))
        .invoke_handler(tauri::generate_handler![packet])
        .setup(move |app| {
            let bench = std::env::var_os("QH_BENCH").is_some();
            for label in ["main", "widget"] {
                let small = label == "widget";
                let path = format!("index.html?window={label}&bench={}", bench as u8);
                let (x, y, w, h) = if small {
                    (860., 50., 350., 480.)
                } else {
                    (35., 50., 800., 600.)
                };
                WebviewWindowBuilder::new(app, label, WebviewUrl::App(path.into()))
                    .title(format!("QuestHUD Lab · {label}"))
                    .data_directory(dir.join("webview"))
                    .position(x, y)
                    .inner_size(w, h)
                    .always_on_top(small)
                    .decorations(!small)
                    .skip_taskbar(small)
                    .build()?;
            }
            let show = MenuItem::with_id(app, "show", "Show main", true, None::<&str>)?;
            let unlock =
                MenuItem::with_id(app, "widget", "Show / unlock widget", true, None::<&str>)?;
            let pass = CheckMenuItem::with_id(
                app,
                "pass",
                "Widget click-through",
                true,
                false,
                None::<&str>,
            )?;
            let quit = MenuItem::with_id(app, "quit", "Quit lab", true, None::<&str>)?;
            app.manage(pass.clone());
            let menu = Menu::with_items(app, &[&show, &unlock, &pass, &quit])?;
            TrayIconBuilder::new()
                .icon(app.default_window_icon().unwrap().clone())
                .tooltip("QuestHUD Lab")
                .menu(&menu)
                .on_menu_event(|app, event| match event.id().as_ref() {
                    "show" => {
                        let _ = app.get_webview_window("main").unwrap().show();
                    }
                    "widget" => {
                        let _ = widget(app, false);
                    }
                    "pass" => {
                        let _ = widget(
                            app,
                            app.state::<CheckMenuItem<tauri::Wry>>()
                                .is_checked()
                                .unwrap_or(false),
                        );
                    }
                    "quit" => app.exit(0),
                    _ => {}
                })
                .build(app)?;
            Ok(())
        })
        .on_window_event(|w, e| {
            if let tauri::WindowEvent::CloseRequested { api, .. } = e {
                if w.label() == "main" {
                    w.app_handle().exit(0)
                } else {
                    api.prevent_close();
                    let _ = w.hide();
                }
            }
        })
        .run(tauri::generate_context!())?;
    Ok(())
}
#[cfg(feature = "baseline")]
struct Db(Mutex<rusqlite::Connection>);
#[cfg(feature = "baseline")]
fn db(s: &Db) -> Result<std::sync::MutexGuard<'_, rusqlite::Connection>> {
    s.0.lock().map_err(|_| anyhow::anyhow!("lock failed"))
}
