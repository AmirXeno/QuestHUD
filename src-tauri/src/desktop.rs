use super::*;
use anyhow::bail;
use chrono::{Datelike, Local, Timelike};
#[derive(Default)]
pub struct Bell {
    last: i64,
    slot: i64,
    repeat: i64,
    end: i64,
    config: V,
    preview: bool,
}
#[link(name = "user32")]
extern "system" {
    fn MessageBeep(kind: u32) -> i32;
}
fn ring(app: &AppHandle) {
    if cfg!(debug_assertions) && std::env::var_os("QUESTHUD_TEST_PROFILE").is_some() {
        return;
    }
    present(app, "bell");
    unsafe {
        MessageBeep(0x40);
    }
}
fn hide(app: &AppHandle) {
    if let Some(w) = app.get_webview_window("bell") {
        let _ = w.hide();
    }
}
pub fn respond(app: &AppHandle, op: &str) -> Result<()> {
    let state = app.state::<Mutex<Bell>>();
    let mut b = state.lock().unwrap();
    if op == "preview" {
        ensure!(b.repeat == 0, "A reminder is already active");
        b.preview = true;
        drop(b);
        ring(app);
        return Ok(());
    }
    if b.preview {
        b.preview = false;
    } else if op == "later" && b.repeat > 0 {
        b.repeat = now() + 600000
    } else {
        b.repeat = 0
    }
    drop(b);
    hide(app);
    if op == "open" {
        present(app, "main");
        app.emit_to("main", "open-board", ())?
    }
    Ok(())
}
pub fn pulse(app: &AppHandle, p: &V, at: i64) {
    let state = app.state::<Mutex<Bell>>();
    let mut b = state.lock().unwrap();
    let cfg = &p["boardReminder"];
    let t = Local::now();
    let minute = (t.hour() * 60 + t.minute()) as i64;
    let parse = |k: &str| {
        cfg[k]
            .as_str()
            .and_then(|s| chrono::NaiveTime::parse_from_str(s, "%H:%M").ok())
            .map(|x| (x.hour() * 60 + x.minute()) as i64)
    };
    let interval = cfg["mode"] == "interval";
    let (start, end) = if interval {
        (
            parse("windowStart").unwrap_or(0),
            parse("windowEnd").unwrap_or(1440),
        )
    } else {
        (0, 1440)
    };
    let active = cfg["enabled"] == true
        && p["notifications"] != false
        && cfg["days"]
            .as_array()
            .is_none_or(|a| a.contains(&json!(t.weekday().num_days_from_sunday())))
        && if start < end {
            minute >= start && minute < end
        } else {
            minute >= start || minute < end
        };
    let gap = at - b.last;
    let stale = b.last == 0 || !(0..=90000).contains(&gap) || b.config != *cfg;
    b.last = at;
    if b.config != *cfg {
        b.config = cfg.clone()
    }
    let slot = at / 60000;
    let fresh = b.slot != slot;
    b.slot = slot;
    if stale || !active || at >= b.end {
        if b.repeat > 0 {
            b.repeat = 0;
            hide(app)
        }
    }
    if !active || stale || b.preview {
        return;
    }
    if b.repeat > 0 {
        if at >= b.repeat {
            b.repeat = at + 600000;
            drop(b);
            ring(app)
        }
        return;
    }
    let due = if interval {
        (slot - cfg["anchor"].as_i64().unwrap_or(0) / 60000)
            % cfg["intervalMinutes"].as_i64().unwrap_or(60).max(15)
            == 0
    } else {
        parse("time") == Some(minute)
    };
    if fresh && due {
        b.end = slot * 60000 + ((if end > minute { end } else { 1440 }) - minute) * 60000;
        b.repeat = at + 600000;
        drop(b);
        ring(app)
    }
}
// Compact views are temporary. Keep the full dimensions in logical pixels
// so moving a folded widget between monitors preserves its apparent size.
#[derive(Default)]
pub struct WidgetSize(Mutex<Option<tauri::LogicalSize<f64>>>);

pub fn expanded_size(w: &WebviewWindow) -> Result<tauri::PhysicalSize<u32>> {
    let saved = *w.state::<WidgetSize>().0.lock().unwrap();
    match saved {
        Some(size) => Ok(size.to_physical(w.scale_factor()?)),
        None => Ok(w.inner_size()?),
    }
}

#[tauri::command]
pub fn widget_height(window: WebviewWindow, height: Option<u32>) -> Result<(), String> {
    (|| -> Result<()> {
        ensure!(window.label() == "widget", "Widget only");
        let state = window.state::<WidgetSize>();
        let full = expanded_size(&window)?.to_logical::<f64>(window.scale_factor()?);
        if let Some(h) = height {
            ensure!((36..=480).contains(&h), "Invalid panel height");
            window.set_min_size(Some(tauri::LogicalSize::new(288., 36.)))?;
            window.set_resizable(false)?;
            if let Err(e) = window.set_size(tauri::LogicalSize::new(full.width, h as f64)) {
                if state.0.lock().unwrap().is_none() {
                    window.set_resizable(true)?;
                    window.set_min_size(Some(tauri::LogicalSize::new(288., 180.)))?;
                }
                return Err(e.into());
            }
            *state.0.lock().unwrap() = Some(full);
        } else {
            window.set_resizable(true)?;
            window.set_min_size(Some(tauri::LogicalSize::new(288., 180.)))?;
            window.set_size(full)?;
            *state.0.lock().unwrap() = None;
        }
        Ok(())
    })()
    .map_err(|e| e.to_string())
}

// Windows toggles the menu check before dispatching its event. Explicit
// requests come from the widget, unlock, reset or display placement.
fn apply_click_mode(
    checked: bool,
    requested: Option<bool>,
    set_check: impl Fn(bool) -> Result<()>,
    set_window: impl FnOnce(bool) -> Result<()>,
) -> Result<()> {
    let enabled = requested.unwrap_or(checked);
    if enabled != checked {
        set_check(enabled)?;
    }
    if let Err(err) = set_window(enabled) {
        set_check(if requested.is_none() { !checked } else { checked })?;
        return Err(err);
    }
    Ok(())
}

pub fn click_through(app: &AppHandle, requested: Option<bool>) -> Result<()> {
    let item = app.state::<CheckMenuItem<tauri::Wry>>();
    apply_click_mode(
        item.is_checked()?,
        requested,
        |checked| Ok(item.set_checked(checked)?),
        |enabled| {
            app.get_webview_window("widget")
                .context("Widget unavailable")?
                .set_ignore_cursor_events(enabled)?;
            Ok(())
        },
    )
}

#[test]
fn widget_toggle_unlock_and_failure_recovery() -> Result<()> {
    use std::cell::Cell;
    let check = Cell::new(false);
    let window = Cell::new(false);
    let set = |value| {
        check.set(value);
        Ok(())
    };
    for (request, expected) in [(None, true), (None, false), (Some(true), true), (Some(false), false)] {
        if request.is_none() {
            check.set(!check.get());
        }
        apply_click_mode(check.get(), request, set, |value| {
            window.set(value);
            Ok(())
        })?;
        assert_eq!((check.get(), window.get()), (expected, expected));
    }
    for request in [None, Some(true)] {
        check.set(request.is_none());
        assert!(apply_click_mode(check.get(), request, set, |_| bail!("failed")).is_err());
        assert!(!check.get());
    }
    Ok(())
}

pub fn place(app: &AppHandle, which: &str) -> Result<()> {
    let w = app
        .get_webview_window("widget")
        .context("Widget unavailable")?;
    let monitors = w.available_monitors()?;
    let m = if which == "reset" {
        w.primary_monitor()?.context("No display")?
    } else {
        monitors
            .get(which.parse::<usize>()?)
            .context("Display disconnected")?
            .clone()
    };
    let scale = m.scale_factor();
    let size = if which == "reset" {
        w.set_resizable(true)?;
        w.set_min_size(Some(tauri::LogicalSize::new(288., 180.)))?;
        *w.state::<WidgetSize>().0.lock().unwrap() = None;
        w.emit("widget-reset", ())?;
        tauri::LogicalSize::new(300., 560.)
    } else {
        w.inner_size()?.to_logical::<f64>(w.scale_factor()?)
    };
    let area = m.work_area();
    click_through(app, Some(false))?;
    w.set_size(tauri::LogicalSize::new(
        size.width.min(area.size.width as f64 / scale),
        size.height.min(area.size.height as f64 / scale),
    ))?;
    w.set_position(tauri::PhysicalPosition::new(
        area.position.x + 12,
        area.position.y + 12,
    ))?;
    present(app, "widget");
    Ok(())
}
#[tauri::command]
pub fn monitors(app: AppHandle) -> Result<Vec<String>, String> {
    app.available_monitors()
        .map(|ms| {
            ms.iter()
                .enumerate()
                .map(|(i, m)| {
                    format!(
                        "Display {} · {} × {}",
                        i + 1,
                        m.size().width,
                        m.size().height
                    )
                })
                .collect()
        })
        .map_err(|e| e.to_string())
}
pub fn merge(c: &mut Connection, raw: &[u8]) -> Result<Update> {
    use sha2::{Digest, Sha256};
    let hash = format!("{:x}", Sha256::digest(raw));
    let temp = std::path::Path::new(":memory:");
    let mut staging = open(temp)?;
    let mut incoming = migrate::convert(&mut staging, raw)?.rows;
    let tx = c.transaction()?;
    if tx.query_row("SELECT count(*) FROM legacy WHERE hash=?", [&hash], |r| {
        r.get::<_, i64>(0)
    })? != 0
    {
        return snapshot(&tx);
    }
    let current = snapshot(&tx)?.rows;
    let mut e = Edit {
        c: &tx,
        rows: Rows::new(),
        at: now(),
    };
    // v4 categories often have only a numeric ID. Reuse an unambiguous
    // previously imported identity and remap references with it.
    let mut categories = std::collections::BTreeMap::new();
    for (key, v) in &incoming {
        if let Some(id) = key.strip_prefix("category:") {
            if !v["uid"].is_string() {
                let suffix = format!("-category-{}", v["id"]);
                let mut matches = current
                    .keys()
                    .filter(|k| k.starts_with("category:legacy-") && k.ends_with(&suffix));
                if let Some(old) = matches.next() {
                    ensure!(matches.next().is_none(), "Ambiguous category identity");
                    categories.insert(id.to_owned(), old[9..].to_owned());
                }
            }
        }
        if !key.starts_with("category:") && key.contains(&format!("legacy-{hash}-")) {
            bail!("This export lacks stable record IDs. Import it into an empty profile instead.");
        }
    }
    // A template and day identify one occurrence even across different exports.
    let mut aliases = std::collections::BTreeMap::new();
    for (k, v) in &incoming {
        if k.starts_with("occ:") {
            if let Some(existing) = current.get(k) {
                if v["task"] != existing["task"] {
                    aliases.insert(
                        v["task"].as_str().context("Occurrence ID")?.to_owned(),
                        existing["task"].as_str().context("Existing ID")?.to_owned(),
                    );
                }
            }
        }
    }
    for v in incoming.values_mut() {
        if let Some(id) = v["category"].as_str().and_then(|k| categories.get(k)) {
            v["category"] = json!(id)
        }
        if let Some(id) = v["task"].as_str().and_then(|id| aliases.get(id)) {
            v["task"] = json!(id)
        }
        if let Some(out) = v["outcomes"].as_object_mut() {
            for (old, new) in &aliases {
                if let Some(value) = out.remove(old) {
                    out.insert(new.clone(), value);
                }
            }
        }
    }
    for (mut key, v) in incoming {
        if let Some(id) = key
            .strip_prefix("category:")
            .and_then(|k| categories.get(k))
        {
            key = format!("category:{id}")
        }
        if key.starts_with("prefs:") {
            continue;
        }
        if let Some(id) = key.strip_prefix("t:").and_then(|id| aliases.get(id)) {
            key = format!("t:{id}")
        }
        if key.starts_with("a:") {
            key = format!(
                "a:{}:{}",
                v["day"].as_str().unwrap(),
                v["task"].as_str().unwrap()
            )
        }
        if key.starts_with("timer:") {
            let id = v["task"].as_str().context("Missing timer task")?;
            key = format!("timer:{id}");
            if current.contains_key(&format!("s:{}", v["id"].as_str().unwrap_or(""))) {
                continue;
            }
            if current.contains_key(&key) {
                bail!("Resolve existing timers before merging this export")
            }
        }
        if key.starts_with("s:")
            && current.values().any(|x| {
                x["id"] == v["id"]
                    && x["status"].as_str().is_some_and(|s| {
                        matches!(
                            s,
                            "paused" | "running" | "recovery" | "expired" | "ready" | "break"
                        )
                    })
            })
        {
            bail!("Finish overlapping sessions before merging")
        }
        match current.get(&key) {
            None => e.put(&key, v),
            Some(old) if *old != v => e.put(
                &format!("conflict:{}", uid()),
                json!({"key":key,"left":v,"right":old,"source":"import","at":e.at}),
            ),
            _ => {}
        }
    }
    tx.execute(
        "INSERT INTO legacy VALUES(?,?)",
        rusqlite::params![hash, raw],
    )?;
    e.commit(&uid())?;
    verify(&tx)?;
    let result = snapshot(&tx)?;
    tx.commit()?;
    Ok(result)
}
