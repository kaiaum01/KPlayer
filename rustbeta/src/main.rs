mod player;

use player::Player;
use sdl2::controller::Button;
use sdl2::event::Event;
use sdl2::keyboard::Keycode;
use sdl2::pixels::Color;
use sdl2::rect::Rect;
use sdl2::render::WindowCanvas;
use sdl2::ttf::Font;
use std::path::{Path, PathBuf};

const WIDTH: u32 = 640;
const HEIGHT: u32 = 480;
const ROWS: usize = 7;
const BACKGROUND: Color = Color::RGB(13, 17, 25);
const SURFACE: Color = Color::RGB(24, 32, 45);
const SELECTED: Color = Color::RGB(35, 65, 62);
const TEXT: Color = Color::RGB(238, 242, 249);
const MUTED: Color = Color::RGB(172, 185, 200);
const ACCENT: Color = Color::RGB(112, 234, 187);

fn main() {
    if let Err(error) = run() {
        eprintln!("K Player RustBeta: {error}");
        std::process::exit(1);
    }
}

fn run() -> Result<(), String> {
    let mut args = std::env::args_os().skip(1);
    let folder = PathBuf::from(args.next().unwrap_or_else(|| "midias".into()));
    let tracks = scan(&folder)?;

    let sdl = sdl2::init()?;
    let video = sdl.video()?;
    let controllers = sdl.game_controller()?;
    let mut connected = Vec::new();
    for index in 0..controllers.num_joysticks()? {
        if let Ok(controller) = controllers.open(index) {
            connected.push(controller);
        }
    }

    let mut window = video.window("K Player RustBeta", WIDTH, HEIGHT);
    window.position_centered();
    if std::env::var_os("KPLAYER_RUSTBETA_FULLSCREEN").is_some() {
        window.fullscreen_desktop();
    }
    let mut canvas = window
        .build()
        .map_err(|error| error.to_string())?
        .into_canvas()
        .build()
        .map_err(|error| error.to_string())?;
    canvas
        .set_logical_size(WIDTH, HEIGHT)
        .map_err(|error| error.to_string())?;

    let ttf = sdl2::ttf::init().map_err(|error| error.to_string())?;
    let font = sdl2::rwops::RWops::from_bytes(include_bytes!(
        "../../extras/fontes-modernas/Interface.ttf"
    ))?;
    let body = ttf.load_font_from_rwops(font, 19)?;
    let font =
        sdl2::rwops::RWops::from_bytes(include_bytes!("../../extras/fontes-modernas/Bold.ttf"))?;
    let title = ttf.load_font_from_rwops(font, 30)?;

    let player = Player::new();
    let mut selected: usize = 0;
    let mut current = None;
    let mut error = None;
    let mut last_status = String::new();
    let mut events = sdl.event_pump()?;

    'app: loop {
        let mut redraw = false;
        if let Some(event) = events.wait_event_timeout(100) {
            match event {
                Event::Quit { .. }
                | Event::KeyDown {
                    keycode: Some(Keycode::Escape),
                    ..
                }
                | Event::ControllerButtonDown {
                    button: Button::Back,
                    ..
                } => break 'app,
                Event::KeyDown {
                    keycode: Some(Keycode::Up),
                    ..
                }
                | Event::ControllerButtonDown {
                    button: Button::DPadUp,
                    ..
                } => {
                    selected = selected.saturating_sub(1);
                    redraw = true;
                }
                Event::KeyDown {
                    keycode: Some(Keycode::Down),
                    ..
                }
                | Event::ControllerButtonDown {
                    button: Button::DPadDown,
                    ..
                } => {
                    selected = (selected + 1).min(tracks.len().saturating_sub(1));
                    redraw = true;
                }
                Event::KeyDown {
                    keycode: Some(Keycode::Return),
                    repeat: false,
                    ..
                }
                | Event::ControllerButtonDown {
                    button: Button::A, ..
                } => {
                    if let (Ok(player), Some(track)) = (&player, tracks.get(selected)) {
                        error = player.open(track).err();
                        current = error.is_none().then_some(selected);
                    }
                    redraw = true;
                }
                Event::KeyDown {
                    keycode: Some(Keycode::Space),
                    repeat: false,
                    ..
                }
                | Event::ControllerButtonDown {
                    button: Button::Start,
                    ..
                } => {
                    if let (Ok(player), Some(_)) = (&player, current) {
                        player.pause();
                    }
                }
                Event::KeyDown {
                    keycode: Some(Keycode::Backspace),
                    repeat: false,
                    ..
                }
                | Event::ControllerButtonDown {
                    button: Button::B, ..
                } => {
                    if let Ok(player) = &player {
                        player.stop();
                    }
                    current = None;
                    error = None;
                    redraw = true;
                }
                Event::ControllerDeviceAdded { which, .. } => {
                    if let Ok(controller) = controllers.open(which) {
                        if !connected
                            .iter()
                            .any(|device| device.instance_id() == controller.instance_id())
                        {
                            connected.push(controller);
                        }
                    }
                }
                Event::ControllerDeviceRemoved { which, .. } => {
                    connected.retain(|device| device.instance_id() != which);
                }
                Event::Window { .. } => redraw = true,
                _ => {}
            }
        }

        let status = match (&player, &error) {
            (Err(message), _) | (_, Some(message)) => message.as_str(),
            (Ok(player), None) => player.status(),
        };
        if redraw || last_status != status {
            draw(
                &mut canvas,
                &title,
                &body,
                &tracks,
                selected,
                current,
                status,
            )?;
            last_status = status.to_owned();
        }
    }
    Ok(())
}

fn scan(folder: &Path) -> Result<Vec<PathBuf>, String> {
    let directory = std::path::absolute(folder)
        .map_err(|error| format!("Pasta de músicas {}: {error}", folder.display()))?;
    let entries = directory
        .read_dir()
        .map_err(|error| format!("Pasta de músicas {}: {error}", directory.display()))?;
    let mut tracks = Vec::new();
    for entry in entries {
        let path = entry.map_err(|error| error.to_string())?.path();
        let extension = path
            .extension()
            .and_then(|value| value.to_str())
            .unwrap_or_default();
        if matches!(
            extension.to_ascii_lowercase().as_str(),
            "mp3" | "flac" | "ogg" | "opus" | "wav" | "m4a" | "aac" | "wma" | "aiff"
        ) && path.is_file()
        {
            tracks.push(path);
        }
    }
    tracks.sort_unstable();
    Ok(tracks)
}

fn draw(
    canvas: &mut WindowCanvas,
    title: &Font<'_, '_>,
    body: &Font<'_, '_>,
    tracks: &[PathBuf],
    selected: usize,
    current: Option<usize>,
    status: &str,
) -> Result<(), String> {
    canvas.set_draw_color(BACKGROUND);
    canvas.clear();
    label(canvas, title, "K Player RustBeta", 24, 18, TEXT)?;
    label(canvas, body, "Músicas locais", 24, 60, ACCENT)?;

    if tracks.is_empty() {
        label(canvas, body, "Nenhuma música nesta pasta.", 24, 112, MUTED)?;
    }
    let start = selected / ROWS * ROWS;
    for (index, track) in tracks.iter().enumerate().skip(start).take(ROWS) {
        let y = 98 + (index - start) as i32 * 38;
        canvas.set_draw_color(if index == selected { SELECTED } else { SURFACE });
        canvas.fill_rect(Rect::new(24, y, 592, 34))?;
        let name = track.file_name().unwrap_or_default().to_string_lossy();
        let color = if current == Some(index) { ACCENT } else { TEXT };
        label(canvas, body, &name, 36, y + 5, color)?;
    }

    label(canvas, body, status, 24, 381, ACCENT)?;
    label(
        canvas,
        body,
        "↑↓ Navegar   Enter/A Tocar   Espaço/Start Pausar",
        24,
        415,
        MUTED,
    )?;
    label(
        canvas,
        body,
        "Backspace/B Parar   Esc/Select Sair",
        24,
        442,
        MUTED,
    )?;
    canvas.present();
    Ok(())
}

fn label(
    canvas: &mut WindowCanvas,
    font: &Font<'_, '_>,
    text: &str,
    x: i32,
    y: i32,
    color: Color,
) -> Result<(), String> {
    let mut text = text.replace('\0', "�");
    let max_width = WIDTH - x as u32 - 24;
    if font.size_of(&text).map_err(|error| error.to_string())?.0 > max_width {
        let mut ends: Vec<_> = text.char_indices().map(|(offset, _)| offset).collect();
        while let Some(end) = ends.pop() {
            let shortened = format!("{}…", &text[..end]);
            if font
                .size_of(&shortened)
                .map_err(|error| error.to_string())?
                .0
                <= max_width
            {
                text = shortened;
                break;
            }
        }
    }
    let surface = font
        .render(&text)
        .blended(color)
        .map_err(|error| error.to_string())?;
    let textures = canvas.texture_creator();
    let texture = textures
        .create_texture_from_surface(&surface)
        .map_err(|error| error.to_string())?;
    canvas.copy(
        &texture,
        None,
        Rect::new(x, y, surface.width(), surface.height()),
    )
}
