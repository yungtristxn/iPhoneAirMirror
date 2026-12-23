#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]
mod audio_timing;
#[cfg(feature = "decoder-lab")]
mod decoder_experiment;
mod native;
mod protocol;
mod runtime;
mod settings;
use anyhow::{Context, Result, bail};
use std::{net::IpAddr, path::PathBuf};
const HELP: &str = "\
iPhone Air Mirror

Options
  --mute              start muted
  --resolution N      1080, 1440 or 2160 (default: highest this PC supports)
  --fps N             30 or 60 (default: 60)
  --latency-ms N      60 to 250 (default: 80)
  --display-width N   even picture width to request, in pixels
  --bind IP           local IPv4 address (default: 0.0.0.0)
  --port N            control port (default: 7000)
  --data-dir PATH     folder for settings, identity and log

Testing
  --ui-preview        show a test video, no network
  --ui-test           silent UI and GPU tests
  --self-test         all media tests, plays a test tone
  --ui-test-dir PATH  save UI images during a test
  --ui-artwork PATH   save UI images only
  --no-discovery      do not announce this PC on the network
  --seconds N         stop after N seconds
  --hidden            hide the window
  --provision-worker  let the audio decoder run from this EXE, then exit

Keys
  M mute, Up/Down volume, F11 fullscreen, 0 default size, T keep on top,
  C hide controls, D disconnect, Esc leave fullscreen or disconnect, Alt+F4 close";
fn main() {
    if let Err(e) = run() {
        eprintln!("iPhone Air Mirror: {e:#}");
        if !std::env::args().any(|a| {
            matches!(
                a.as_str(),
                "--hidden"
                    | "--self-test"
                    | "--ui-test"
                    | "--ui-artwork"
                    | "--codec-worker"
                    | "--provision-worker"
                    | "--decoder-experiment"
            )
        }) {
            let details = e.chain().skip(1).map(ToString::to_string);
            let details = details.collect::<Vec<_>>().join("\n");
            native::show_error(&if details.is_empty() {
                e.to_string()
            } else {
                format!("{e}\n\nDetails:\n{details}")
            });
        }
        std::process::exit(1);
    }
}
fn run() -> Result<()> {
    let args: Vec<String> = std::env::args().skip(1).collect();
    if args == ["--codec-worker"] {
        return native::worker_main();
    }
    if args
        .first()
        .is_some_and(|arg| arg == "--decoder-experiment")
    {
        #[cfg(feature = "decoder-lab")]
        return decoder_experiment::run(&args[1..]);
        #[cfg(not(feature = "decoder-lab"))]
        bail!("Decoder comparison requires a separate decoder-lab build.");
    }
    if args == ["--provision-worker"] {
        native::provision_worker()
            .context("provision isolated worker access for this executable")?;
        println!("Audio decoder access is ready for this executable.");
        return Ok(());
    }
    if args.iter().any(|s| s == "--help") {
        if native::attach_console() {
            println!();
        }
        if cfg!(feature = "decoder-lab") {
            println!(
                "iPhone Air Mirror decoder experiment\n  --provision-worker\n  --decoder-experiment --experiment-out <new directory under local/> --experiment-sessions <1..50>\nDecode-only synthetic tests; this build does not advertise or receive mirroring."
            );
            return Ok(());
        }
        println!("{HELP}");
        return Ok(());
    }
    // Decode-only builds remain incapable of opening a receiver.
    ensure_experimental_launch_allowed()?;
    if args.first().is_some_and(|arg| arg == "--ui-artwork") {
        anyhow::ensure!(
            args.len() == 2,
            "--ui-artwork needs one folder and no other option."
        );
        let directory = PathBuf::from(&args[1]);
        std::fs::create_dir_all(&directory)?;
        native::render_artwork(&directory.to_string_lossy())?;
        println!(
            "PASS: generated native UI artwork and control checks; no audio endpoint, receiver or media session opened."
        );
        return Ok(());
    }
    let mut bind: IpAddr = "0.0.0.0".parse()?;
    let mut port = 7000;
    let mut resolution = None;
    let mut display_width = None;
    let mut fps = 60;
    let mut playout_ms = protocol::clock::DEFAULT_PLAYOUT_MS;
    let mut seconds = None;
    let mut advertise = true;
    let mut hidden = false;
    let mut muted = false;
    let mut probe = false;
    let mut silent_probe = false;
    let mut preview = false;
    let mut ui_test_dir = None;
    let mut explicit_data = None;
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--bind" => {
                i += 1;
                bind = option(&args, i, "--bind needs a local IPv4 address.")?;
            }
            "--fps" => {
                i += 1;
                fps = option(&args, i, "--fps needs 30 or 60.")?;
                anyhow::ensure!(matches!(fps, 30 | 60), "--fps needs 30 or 60.");
            }
            "--latency-ms" => {
                i += 1;
                let message = "--latency-ms needs a number from 60 to 250.";
                playout_ms = option(&args, i, message)?;
                anyhow::ensure!(protocol::clock::Clock::new(playout_ms).is_ok(), message);
            }
            "--resolution" => {
                i += 1;
                let message = "--resolution needs 1080, 1440 or 2160.";
                let requested = option(&args, i, message)?;
                anyhow::ensure!(matches!(requested, 1080 | 1440 | 2160), message);
                resolution = Some(requested);
            }
            "--display-width" => {
                i += 1;
                let message = "--display-width needs an even number from 48 to 3840.";
                let requested: u32 = option(&args, i, message)?;
                anyhow::ensure!(
                    (48..=3840).contains(&requested) && requested.is_multiple_of(2),
                    message
                );
                display_width = Some(requested);
            }
            "--port" => {
                i += 1;
                port = option(&args, i, "--port needs a number from 0 to 65535.")?;
            }
            "--seconds" => {
                i += 1;
                seconds = Some(option::<u64>(&args, i, "--seconds needs a number.")?);
            }
            "--data-dir" => {
                i += 1;
                explicit_data = Some(option(&args, i, "--data-dir needs a folder.")?);
            }
            "--no-discovery" => advertise = false,
            "--hidden" => hidden = true,
            "--mute" => muted = true,
            "--self-test" => probe = true,
            "--ui-test" => {
                probe = true;
                silent_probe = true;
            }
            "--ui-preview" => preview = true,
            "--ui-test-dir" => {
                i += 1;
                ui_test_dir = Some(option::<PathBuf>(
                    &args,
                    i,
                    "--ui-test-dir needs a folder.",
                )?);
            }
            _ => bail!(
                "Unknown option: {}\n\nUse --help to see all options.",
                args[i]
            ),
        }
        i += 1;
    }
    anyhow::ensure!(
        ui_test_dir.is_none() || probe,
        "--ui-test-dir needs --ui-test or --self-test."
    );
    anyhow::ensure!(
        !(preview && probe),
        "Use either --ui-preview or a test option, not both."
    );
    anyhow::ensure!(bind.is_ipv4(), "--bind needs a local IPv4 address.");
    let receiving = !probe && !preview;
    // Validation runs are hidden or local and may overlap a normal receiver.
    if receiving && !hidden && advertise && !native::single_instance() {
        return Ok(());
    }
    let data = if receiving {
        data_directory(explicit_data)?
    } else {
        PathBuf::new()
    };
    let window_state = data.join("window.txt");
    let saved = (receiving && !hidden)
        .then(|| settings::load_window(&window_state))
        .flatten();
    let startup = std::time::Instant::now();
    let app = native::App::open(hidden || probe, saved.as_ref()).context(
        "Windows couldn't start hardware video. Update your graphics driver, then try again.",
    )?;
    let native_ms = startup.elapsed().as_secs_f64() * 1000.0;
    if preview {
        app.title("iPhone Air Mirror (preview)");
        app.video_probe()?;
        let deadline = native::now() + seconds.unwrap_or(600) as f64;
        while native::now() < deadline {
            match app.pump(100)? {
                0 => break,
                2 => app.reset()?,
                _ => {}
            }
        }
        println!("Synthetic UI preview complete: {}", app.stats());
        return Ok(());
    }
    if probe && !silent_probe {
        let mut worker = native::Worker::start().context("isolated native codec startup")?;
        anyhow::ensure!(worker.call(4, &[])? == [1], "worker probe");
        worker.configure(8)?;
        worker.configure(4)?;
    }
    if probe {
        if let Some(path) = &ui_test_dir {
            std::fs::create_dir_all(path)?;
        }
        app.ui_probe(
            &ui_test_dir
                .as_ref()
                .map(|p| p.to_string_lossy())
                .unwrap_or_default(),
        )?;
        app.video_probe()?;
        if silent_probe {
            native::codec_probe_silent()?;
            println!(
                "PASS: silent native UI, synthetic hardware video and isolated codec/IPC regression. No audio samples submitted.\n{}\nNo physical iPhone, sound or desktop-composition acceptance claimed.",
                app.stats()
            );
        } else {
            native::codec_probe(&app)?;
            println!(
                "PASS: native frameless UI geometry, hover volume/mute/reset/fullscreen/close controls; synthetic landscape/portrait H.264 decoded into D3D11 decoder surfaces and presented; known-answer FairPlay; AAC-ELD decoded in zero-capability AppContainer and sent to WASAPI.\n{}\nSynthetic media evidence only; iPhone and sustained A/V acceptance remain separate.",
                app.stats()
            );
        }
        return Ok(());
    }
    // Normal receiver startup can stay quiet even if Photos opens a Live Photo
    // or negotiates audio automatically. Tests retain their own silent routing.
    app.set_muted(muted);
    let mut profile = protocol::VideoProfile::new(
        resolution.unwrap_or(if app.hevc_available() { 2160 } else { 1080 }),
        app.hevc_available(),
    )?
    .with_fps(fps)?;
    let width = match display_width {
        Some(width) => width,
        None => {
            let path = data.join("display-aspect.txt");
            settings::load_display_aspect(&path)
                .with_context(|| {
                    format!(
                        "The picture shape in {} isn't valid. Delete that file, then open the app again.",
                        path.display()
                    )
                })?
                .unwrap_or(settings::DisplayAspect::IPHONE)
                .width_for(profile.height)?
        }
    };
    profile = profile.with_display_width(width)?;
    // A copied or extracted executable lacks the codec worker's read/execute
    // grant. Add only that, once; an existing grant is never rewritten. A refusal
    // surfaces below, where the worker itself fails to start.
    if let Err(error) = native::provision_worker() {
        eprintln!("codec worker access: {error:#}");
    }
    let mut receiver = runtime::ReceiverApp::new(
        &data,
        bind,
        port,
        advertise,
        app.waker()?,
        profile,
        playout_ms,
    )?;
    receiver.shared.log(&format!(
        "startup native_ms={native_ms:.1} listener_ready_ms={:.1}",
        startup.elapsed().as_secs_f64() * 1000.0
    ));
    println!(
        "iPhone Air Mirror ready. Select it in iPhone Control Center > Screen Mirroring.\nLog: {}",
        data.join("receiver.log").display()
    );
    let result = receiver
        .run(&app, seconds)
        .context("iPhone Air Mirror stopped unexpectedly. Open it again.");
    if !hidden && let Err(error) = settings::save_window(&window_state, &app.preferences()) {
        receiver
            .shared
            .log(&format!("window state not saved: {error}"));
    }
    result
}
/// The same sentence covers a missing and an invalid value.
fn option<T: std::str::FromStr>(args: &[String], index: usize, message: &'static str) -> Result<T> {
    args.get(index)
        .and_then(|value| value.parse().ok())
        .context(message)
}
/// Portable copies carry a `local` folder. Everything else uses the profile, so
/// shortcuts and taskbar pins share one identity.
fn data_directory(explicit: Option<PathBuf>) -> Result<PathBuf> {
    if let Some(path) = explicit {
        return Ok(path);
    }
    let executable = std::env::current_exe()?;
    let directory = executable.parent().context("executable directory")?;
    let portable = directory.join("local");
    // Setup marks its folder. A beta may have left a `local` folder in there.
    let installed = directory.join("installation-owner.txt").is_file();
    if !installed && portable.is_dir() && writable_directory(&portable) {
        return Ok(portable);
    }
    let path = PathBuf::from(
        std::env::var_os("LOCALAPPDATA").context("Your Windows profile folder is unavailable.")?,
    )
    .join("iPhone Air Mirror");
    anyhow::ensure!(
        writable_directory(&path),
        "iPhone Air Mirror can't write to {}. Check the folder's permissions and free space, then try again.",
        path.display()
    );
    Ok(path)
}
fn ensure_experimental_launch_allowed() -> Result<()> {
    anyhow::ensure!(
        !cfg!(feature = "decoder-lab"),
        "This build is a decode-only experiment. Use --decoder-experiment, or run the preserved working iPhone Air Mirror receiver."
    );
    Ok(())
}
fn writable_directory(path: &std::path::Path) -> bool {
    if std::fs::create_dir_all(path).is_err() {
        return false;
    }
    let probe = path.join(format!(
        ".airmirror-write-check-{}-{:016x}",
        std::process::id(),
        rand::random::<u64>()
    ));
    let Ok(file) = std::fs::OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&probe)
    else {
        return false;
    };
    drop(file);
    std::fs::remove_file(probe).is_ok()
}
