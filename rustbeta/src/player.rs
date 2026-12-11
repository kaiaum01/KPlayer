use libloading::Library;
use std::ffi::{c_char, c_int, c_void, CString};
use std::path::Path;
use std::ptr::NonNull;

type Handle = *mut c_void;
type Release = unsafe extern "C" fn(Handle);

pub struct Player {
    instance: NonNull<c_void>,
    player: NonNull<c_void>,
    release_instance: Release,
    release_player: Release,
    new_media: unsafe extern "C" fn(Handle, *const c_char) -> Handle,
    release_media: Release,
    set_media: unsafe extern "C" fn(Handle, Handle),
    play: unsafe extern "C" fn(Handle) -> c_int,
    pause: unsafe extern "C" fn(Handle),
    stop: unsafe extern "C" fn(Handle),
    state: unsafe extern "C" fn(Handle) -> c_int,
    _library: Library,
}

impl Player {
    pub fn new() -> Result<Self, String> {
        let default_library = if cfg!(windows) {
            "libvlc.dll"
        } else {
            "libvlc.so.5"
        };
        let library_path =
            std::env::var_os("KPLAYER_RUSTBETA_VLC").unwrap_or_else(|| default_library.into());

        // These symbols and signatures use the LibVLC 3 API. Keep the library loaded
        // until after the player and instance have been released.
        unsafe {
            let library = Library::new(&library_path)
                .map_err(|error| format!("Falha ao carregar LibVLC 3: {error}"))?;
            let new = *library
                .get::<unsafe extern "C" fn(c_int, *const *const c_char) -> Handle>(b"libvlc_new\0")
                .map_err(vlc_error)?;
            let new_player = *library
                .get::<unsafe extern "C" fn(Handle) -> Handle>(b"libvlc_media_player_new\0")
                .map_err(vlc_error)?;
            let release_instance: Release = *library.get(b"libvlc_release\0").map_err(vlc_error)?;
            let release_player = *library
                .get(b"libvlc_media_player_release\0")
                .map_err(vlc_error)?;
            let new_media = *library.get(b"libvlc_media_new_path\0").map_err(vlc_error)?;
            let release_media = *library.get(b"libvlc_media_release\0").map_err(vlc_error)?;
            let set_media = *library
                .get(b"libvlc_media_player_set_media\0")
                .map_err(vlc_error)?;
            let play = *library
                .get(b"libvlc_media_player_play\0")
                .map_err(vlc_error)?;
            let pause = *library
                .get(b"libvlc_media_player_pause\0")
                .map_err(vlc_error)?;
            let stop = *library
                .get(b"libvlc_media_player_stop\0")
                .map_err(vlc_error)?;
            let state = *library
                .get(b"libvlc_media_player_get_state\0")
                .map_err(vlc_error)?;

            let options = [c"--no-video".as_ptr()];
            let instance = NonNull::new(new(options.len() as c_int, options.as_ptr()))
                .ok_or("Falha ao inicializar LibVLC 3")?;
            let Some(player) = NonNull::new(new_player(instance.as_ptr())) else {
                release_instance(instance.as_ptr());
                return Err("Falha ao criar o reprodutor VLC".into());
            };

            Ok(Self {
                instance,
                player,
                release_instance,
                release_player,
                new_media,
                release_media,
                set_media,
                play,
                pause,
                stop,
                state,
                _library: library,
            })
        }
    }

    pub fn open(&self, path: &Path) -> Result<(), String> {
        let path = path.to_str().ok_or("O caminho precisa estar em UTF-8")?;
        let path = CString::new(path).map_err(|_| "Caminho inválido")?;
        unsafe {
            let media = NonNull::new((self.new_media)(self.instance.as_ptr(), path.as_ptr()))
                .ok_or("Não foi possível abrir o arquivo")?;
            self.stop();
            (self.set_media)(self.player.as_ptr(), media.as_ptr());
            (self.release_media)(media.as_ptr());
            if (self.play)(self.player.as_ptr()) != 0 {
                return Err("Não foi possível iniciar a reprodução".into());
            }
        }
        Ok(())
    }

    pub fn pause(&self) {
        unsafe { (self.pause)(self.player.as_ptr()) }
    }

    pub fn stop(&self) {
        unsafe { (self.stop)(self.player.as_ptr()) }
    }

    pub fn status(&self) -> &'static str {
        match unsafe { (self.state)(self.player.as_ptr()) } {
            1 | 2 => "Carregando",
            3 => "Tocando",
            4 => "Pausado",
            5 => "Parado",
            6 => "Finalizado",
            7 => "Erro de reprodução",
            _ => "Pronto",
        }
    }
}

impl Drop for Player {
    fn drop(&mut self) {
        self.stop();
        unsafe {
            (self.release_player)(self.player.as_ptr());
            (self.release_instance)(self.instance.as_ptr());
        }
    }
}

fn vlc_error(error: libloading::Error) -> String {
    format!("Biblioteca incompatível com LibVLC 3: {error}")
}
