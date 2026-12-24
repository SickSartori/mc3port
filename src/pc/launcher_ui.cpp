#include "pc/launcher_ui.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <mmsystem.h>
#include <xaudio2.h>
#include <wrl/client.h>
#include <xinput.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cwctype>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../../res/launcher_resources.h"
#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "pc/achievements.h"
#include "pc/crash_report.h"
#include "pc/game_pause.h"
#include "pc/gamepad.h"
#include "pc/hle_patches.h"
#include "pc/input_hle.h"
#include "pc/keyboard_bindings.h"
#include "pc/launcher_art.h"
#include "pc/launcher_music.h"
#include "pc/log.h"
#include "pc/nv2a.h"
#include "pc/paths.h"
#include "pc/hud.h"
#include "pc/legal_screen.h"
#include "pc/renderer_d3d11.h"
#include "pc/restart_codes.h"
#include "pc/launcher_style.h"
#include "pc/settings.h"
#include "pc/soundtracks.h"
#include "pc/update_check.h"
#include "pc/update_install.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

#ifndef MC3PORT_VERSION
#define MC3PORT_VERSION "0.0.0"
#endif

namespace xport::pc {
namespace {

using Microsoft::WRL::ComPtr;

constexpr char kRepository[] = "SickSartori/mc3port";

// --- texts: the launcher speaks Windows' language (Italian, Portuguese, Spanish, else English) ---

struct Texts {
    const char *play, *settings, *controls, *about, *quit;
    const char *ready, *ready_lead, *disc_ok, *disc_none, *disc_none_sub, *change, *choose_iso;
    const char *pad_on, *pad_on_sub, *pad_off, *pad_off_sub, *edit;
    const char *tab_display, *tab_graphics, *tab_effects, *tab_game, *tab_audio;
    const char *game_language, *game_language_sub, *like_windows, *fps, *fps_sub, *volume, *music_volume, *music_volume_sub;
    const char *reverb, *reverb_sub;
    const char *aspect, *aspect_sub, *field_of_view, *field_of_view_sub, *window_mode, *window_mode_sub, *windowed, *fullscreen;
    const char *style, *original_sub, *enhanced_sub, *custom_sub, *original, *enhanced, *custom, *scale, *scale_sub;
    const char *anisotropy, *gpu_vertices, *gpu_vertices_sub, *effects, *effects_sub, *on, *off;
    const char *sharpen, *bloom, *bloom_threshold, *saturation, *contrast, *vignette, *occlusion, *occlusion_radius;
    const char *tab_keys, *controls_lead, *press_key, *reset_keys, *system_keys, *full_screen_key, *effects_key, *launcher_keys, *pads_note;
    const char *about_lead, *checking, *up_to_date, *update_found, *update_sub, *open, *logs, *logs_sub, *report, *report_sub, *update_to,
        *legal,
        *credits, *translation_credit, *credits_tab;
    const char *update_now, *update_install_sub, *update_browser_sub, *downloading, *update_failed;
    const char *update_title, *update_lead, *update_big, *update_install, *update_install_note, *update_browser_note,
        *update_page, *update_portable_note, *update_later, *update_progress, *update_ready, *update_install_small;
    const char *welcome, *welcome_lead, *next, *style_title, *style_lead;
    const char *bar_disc, *bar_disc_ok, *bar_disc_none, *bar_pad, *bar_pad_on, *bar_pad_off, *bar_version, *select, *back;
    const char *resume, *back_to_game, *paused, *paused_lead, *exit_game, *exit_lead, *exit_now, *next_start, *menu_key;
    const char *fps_counter, *fps_counter_sub, *background_pause, *background_pause_sub, *resume_hint, *tabs_hint, *play_hint;
    const char *pad_keys, *pad_menu_keys, *motion_blur, *pages_hint, *move_hint, *dpad, *enter_hint;
    const char *light_streaks;
    const char *headlights, *headlights_sub;
    const char *skip_intro, *skip_intro_sub, *legal_screen, *legal_screen_sub, *restart_needed, *restart_lead, *restart_now;
    const char *hud, *hud_sub, *hud_game, *hud_redrawn, *speed_unit, *sharp_2d, *sharp_2d_sub, *sharp_textures, *sharp_textures_sub;
    const char *cheats, *cheats_lead, *cheat_money, *cheat_money_sub, *add_money, *game_codes, *game_codes_lead;
    const char *loading_screens, *loading_screens_sub;
    const char *crash_heading, *crash_sub, *crash_button, *crash_link;
    const char *rtss_heading, *rtss_sub, *saves, *saves_sub, *mods, *mods_sub;
    const char *move_heading, *move_sub, *move_failed, *move_button;
    const char *move_title, *move_lead, *move_now, *move_later;
    const char *vsync, *vsync_sub;
    const char *music, *music_none, *music_building, *music_saving, *music_failed, *music_new, *music_import,
        *music_songs, *music_open, *music_back, *music_add, *music_rename, *music_delete, *music_sure, *music_ok,
        *music_page, *music_previous, *music_next, *music_dialog, *music_files_dialog, *music_new_name;
    const char *back_to_launcher, *back_to_launcher_sub, *back_to_launcher_button, *menu_launcher;
    const char *menu_music, *music_lead;
    const char *support, *support_sub;
    // PS2 loading music (loading_music.cpp)
    const char *custom_radio, *ps2_loading_music, *ps2_settings, *ps2_track_preferences, *ps2_not_installed, *ps2_preview_failed, *ps2_loading_label, *ps2_loading_sub, *ps2_no_tracks, *ps2_tracks_found, *ps2_volume, *ps2_volume_sub, *ps2_stop_test, *ps2_test, *ps2_test_failed, *ps2_fade, *ps2_fade_sub, *ps2_playback_order, *ps2_playback_sub, *ps2_in_order, *ps2_random, *ps2_weighted, *ps2_import_folder, *ps2_play, *ps2_stop, *ps2_folder_missing, *ps2_create_folder_failed, *ps2_import_result;
    const char *upscaling, *upscaling_sub, *upscaling_checking, *upscaling_missing, *profile, *profile_sub, *profile_dlaa,
        *profile_quality, *profile_balanced, *profile_performance;
    const char *rumble, *rumble_sub;
    const char *gamma, *gamma_sub, *brightness, *brightness_sub;
    const char *auto_config, *auto_apply, *auto_done, *fps_screen, *supersampling, *cheats_in_game, *your_pc;
};

const Texts kEnglish = {
    "PLAY", "SETTINGS", "CONTROLS", "ABOUT", "QUIT",
    "READY TO RACE", "The streets of San Diego, Atlanta, Detroit and Tokyo are waiting.", "Disc verified",
    "No disc chosen", "Choose the disc image (ISO) of your Xbox copy (Europe or USA).", "Change", "Choose the ISO",
    "Controller connected", "Xbox, PlayStation and other pads", "No controller", "The keyboard works too", "Edit",
    "Display", "Graphics", "Effects", "Game", "Audio",
    "Game language", "The game's text and speech", "Like Windows", "Frames per second", "60 is smoother; 30 like the Xbox; 120 for a fast processor",
    "Game volume", "Launcher music", "This screen's background music; 0 turns it off",
    "Reverb", "The game's echo in the places it sets one, as the Xbox plays it",
    "Aspect ratio", "16:9 is the game's own widescreen mode; 21:9 fills a wider screen",
    "Field of view", "How wide the camera sees: 100% is the game's own", "Window mode", "Full screen has no border, so Alt+Tab is instant; Alt+Enter or F11 while playing",
    "Window", "Full screen",
    "Style", "The game as it was on the Xbox", "The best this port can show", "Your own values, kept while you try another style",
    "Original", "Enhanced", "Custom",
    "Internal resolution", "Smoother edges, more graphics card work",
    "Texture filter", "Vertices on the graphics card", "Faster; off only for troubleshooting",
    "Modern effects", "Bloom, sharpening, colour and shading (F10 while playing)", "On", "Off",
    "Sharpening", "Light glow", "Glow threshold", "Saturation", "Contrast", "Vignette", "Ambient occlusion",
    "Occlusion size",
    "Game keys", "Controllers work as they are. Choose the keyboard keys here.", "Key? Esc cancels",
    "Restore keys", "PC keys", "Full screen on and off", "Modern effects on and off", "Menus: move, select, back",
    "PlayStation, Switch and most other pads work too, with the buttons in the Xbox positions.",
    "Unofficial native Windows port. No game files included: you need your own copy.", "Looking for updates...",
    "This is the latest version", "Version %s is available", "Opens the release page; nothing downloads by itself",
    "Open", "Log folder", "For bug reports, attach mc3port.log", "Report a problem",
    "The form on GitHub, already filled in, and the log to attach", "Update to %s",
    "Midnight Club is a trademark of Take-Two Interactive / Rockstar Games. This project is not affiliated with them.",
    "Licences, credits and how to contribute: on GitHub",
    "Translated by refresh (version 3)",
    "Credits",
    "Update", "Downloads and checks the installer; then you start it with one click",
    "Your browser downloads the installer; open it to update", "Downloading the update...",
    "The update could not be downloaded or checked",
    "NEW VERSION", "mc3port %s is out. What is new:", "UPDATE", "INSTALL",
    "The launcher closes and the installer opens. Your saves and settings stay.",
    "Your browser downloads the installer: open it and it replaces this version. Your saves and settings stay.",
    "OPEN THE PAGE", "This copy is portable: download the new version from the release page.",
    "Later", "%.1f of %.1f MB", "Update ready", "Install",
    "WELCOME", "You need your own copy: a disc image (ISO) of the Xbox Midnight Club 3: DUB Edition Remix, Europe or USA.",
    "NEXT", "STYLE", "Original is the game as it was on the Xbox, Enhanced the best this port can show. You can change it any time in the settings.",
    "Disc", "Xbox \xC2\xB7 Europe or USA", "none", "Controller", "connected", "not connected", "Version", "Select", "Back",
    "RESUME", "BACK TO GAME", "PAUSED", "The game is paused. F1 or Esc takes you back.", "EXIT THE GAME?",
    "Progress since the last save will be lost.", "EXIT", "Applies the next time the game starts", "In-game menu",
    "Frame counter", "In a corner while playing", "Pause in the background",
    "Opens the menu when you switch windows", "Resume", "Tabs", "Play",
    "D-pad \xC2\xB7 A \xC2\xB7 B \xC2\xB7 LB RB \xC2\xB7 Start", "Controller: move, select, back, tabs, play", "Motion blur", "Pages", "Move", "D-pad",
    "Move \xC2\xB7 right: into the page",
    "Light streaks",
    "Headlights",
    "The light of your headlights: 100% = as on the Xbox",
    "Skip the opening films", "The Rockstar logos and the intro, straight to the title screen",
    "Legal screen", "The game's own, as on the Xbox, or the same with mc3port's credit as its last lines",
    "Restart needed", "For the changes that apply at start; unsaved progress is lost", "Restart now",
    "HUD", "mc3port's: the dials drawn again, sharp at any resolution", "The game's", "HD", "Speed unit",
    "Sharp pictures", "The radar's map, icons, letters and car stickers enlarged with clean edges",
    "Sharp textures", "Roads, buildings and cars from close: enlarged with clean edges (more graphics memory)",
    "CHEATS", "mc3port's own, from the menu during the game; and the game's codes, to look up.",
    "Money", "Added to the career: it stays once the game saves", "+ $10,000", "The game's codes",
    "Type them in the game's menu, Options > Cheat Codes (as found in the game's own check).",
    "Loading screens", "At least this long, to read them as on the Xbox",
    "The game crashed last time", "mc3port-crash-report.zip is ready to attach to a report", "Report", "Report the crash",
    "RivaTuner (RTSS) can slow the game down a lot", "If it stutters: set mc3.exe to detection level None in RTSS, or close RTSS",
    "Save folder", "Your profiles. For a backup, copy the whole xbox_hdd folder",
    "Mods folder", "Files used in place of the game's, by the same path",
    "You have files from an earlier version", "Move your saves and settings to Documents\\mc3port",
    "Could not move them: close what uses them, then try again", "Move",
    "Move your files", "Your saves and settings from an earlier version are in a hidden folder. Move them to Documents\\mc3port, where they are easy to find and copy. Until you do, the game keeps using them where they are.", "Move now", "Later",
    "VSync", "On: the picture never tears, but a slow PC may drop to 30 fps",
    "Your music",
    "No playlists yet. Import a folder (each subfolder becomes a playlist) or make a new playlist from some songs.",
    "Converting %zu of %zu: %s", "Saving", "Something did not work: %s", "New playlist", "Import folder",
    "%zu songs, %s", "Open", "Back", "Add songs", "Rename", "Delete", "Sure?", "OK", "Page %d of %d", "Previous",
    "Next", "Choose your music folder: each subfolder becomes a playlist", "Choose the songs to add", "Playlist %d",
    "BACK TO THE LAUNCHER?",
    "The game closes and the launcher opens again, as at the start: every setting, the disc and your music can be changed there. Progress since the last save is lost.",
    "OPEN THE LAUNCHER", "LAUNCHER",
    "MUSIC", "Your own songs on the game's radio. Make your playlists here (MP3, FLAC, WAV, WMA, M4A); in the game choose one in Pause > Options > Audio Options, the Music selector.",
    "Support the project", "Free, and always will be. A thank-you keeps it going.",
    // PS2 loading music (loading_music.cpp)
    "Custom Radio",
    "PS2 Loading Music",
    "Settings",
    "Track Preferences",
    "Not installed",
    "Preview failed: unsupported or invalid WAV.",
    "PS2 loading music",
    "Optional WAV tracks or original PS2 RAW files (converted on import)",
    "No loading music found. Import numbered RAW or WAV tracks to unlock music settings.",
    "%d of 18 loading tracks found",
    "Volume",
    "Also follows the game's overall volume",
    "Stop test audio",
    "Test audio",
    "Test audio failed: unsupported or invalid WAV.",
    "Fade-out duration",
    "Seconds before playback finishes",
    "Playback order",
    "Weighted unlocks individual track preferences",
    "In order",
    "Random",
    "Weighted",
    "Import folder",
    "Play",
    "Stop",
    "Folder not found.",
    "Cannot create loading_music folder.",
    "Imported %d tracks (%d already installed). They play from the next loading screen.",
    "Upscaling", "NVIDIA DLSS: the game drawn smaller and made sharp at your screen's size", "Checking whether this graphics card has DLSS...",
    "DLSS needs an NVIDIA RTX graphics card and its driver", "Profile", "Drawn at %dp, brought to %dp", "Native (DLAA)", "Quality",
    "Balanced", "Performance",
    "Controller rumble", "How strongly the controllers rumble: 100% is the game's own, 0 turns it off",
    "Gamma", "The 3D scene only, with the modern effects on or off: more is lighter", "Brightness",
    "The 3D scene only: more lifts the dark parts, less darkens it",
    "Automatic setup", "Apply", "Set for this PC: %s", "Your screen runs at %d Hz: %d recommended",
    "supersampling", "In the in-game menu, with a career loaded", "Your PC",
};

const Texts kItalian = {
    "GIOCA", "IMPOSTAZIONI", "CONTROLLI", "INFO", "ESCI",
    "PRONTO A CORRERE", "Le strade di San Diego, Atlanta, Detroit e Tokyo ti aspettano.", "Disco verificato",
    "Nessun disco scelto", "Scegli l'immagine del disco (ISO) della tua copia Xbox (Europa o USA).", "Cambia", "Scegli l'ISO",
    "Controller collegato", "Controller Xbox, PlayStation e altri", "Nessun controller", "Anche la tastiera funziona", "Modifica",
    "Schermo", "Grafica", "Effetti", "Gioco", "Audio",
    "Lingua del gioco", "Testi e voci del gioco", "Come Windows", "Fotogrammi al secondo",
    "60 \xC3\xA8 pi\xC3\xB9 fluido; 30 come l'Xbox; 120 per un processore veloce", "Volume del gioco", "Musica del launcher",
    "La musica di sottofondo di questa schermata; 0 la spegne",
    "Riverbero", "L'eco del gioco nei punti in cui lo imposta, come sull'Xbox",
    "Formato", "16:9 \xC3\xA8 la modalit\xC3\xA0 panoramica del gioco; 21:9 riempie uno schermo pi\xC3\xB9 largo",
    "Campo visivo", "Quanto vede la telecamera: 100% \xC3\xA8 quello del gioco", "Modalit\xC3\xA0 finestra",
    "Lo schermo intero \xC3\xA8 senza bordi, Alt+Tab \xC3\xA8 immediato; Alt+Invio o F11 durante il gioco", "Finestra", "Schermo intero",
    "Stile", "Il gioco com'era sull'Xbox", "Il meglio che questo port sa mostrare", "I tuoi valori, salvati anche se provi un altro stile",
    "Originale", "Migliorata", "Personalizzata", "Risoluzione interna", "Bordi pi\xC3\xB9 lisci, pi\xC3\xB9 lavoro per la scheda video",
    "Filtro delle texture", "Vertici sulla scheda video", "Pi\xC3\xB9 veloce; da spegnere solo in caso di problemi",
    "Effetti moderni", "Bagliore, nitidezza, colori e ombreggiatura (F10 durante il gioco)", "S\xC3\xAC", "No",
    "Nitidezza", "Bagliore delle luci", "Soglia del bagliore", "Saturazione", "Contrasto", "Vignettatura",
    "Ombreggiatura ambientale", "Ampiezza dell'ombreggiatura",
    "Tasti di gioco", "I controller funzionano cos\xC3\xAC come sono. Qui scegli i tasti della tastiera.",
    "Tasto? Esc annulla", "Tasti predefiniti", "Tasti del PC", "Schermo intero s\xC3\xAC/no", "Effetti moderni s\xC3\xAC/no",
    "Menu: muoversi, scegliere, tornare",
    "Controller PlayStation, Switch e quasi tutti gli altri funzionano, con i tasti nelle posizioni Xbox.",
    "Port nativo non ufficiale per Windows. Senza file del gioco: serve la tua copia.",
    "Cerco aggiornamenti...", "Questa \xC3\xA8 l'ultima versione", "\xC3\x88 disponibile la versione %s",
    "Apre la pagina della versione; niente si scarica da solo", "Apri", "Cartella dei log",
    "Per segnalare un problema allega mc3port.log", "Segnala un problema",
    "Il modulo su GitHub, gi\xC3\xA0 compilato, e il log da allegare", "Aggiorna alla %s",
    "Midnight Club \xC3\xA8 un marchio di Take-Two Interactive / Rockstar Games. Progetto non affiliato.",
    "Licenze, crediti e come contribuire: su GitHub",
    "Tradotto da refresh (versione 3)",
    "Crediti",
    "Aggiorna", "Scarica e verifica l'installer, poi lo avvii con un clic",
    "Il browser scarica l'installer: aprilo per aggiornare", "Scarico l'aggiornamento...",
    "Non \xC3\xA8 stato possibile scaricare o verificare l'aggiornamento",
    "NUOVA VERSIONE", "\xC3\x88 uscito mc3port %s. Le novit\xC3\xA0:", "AGGIORNA", "INSTALLA",
    "Il launcher si chiude e si apre l'installer. Salvataggi e impostazioni restano.",
    "Il browser scarica l'installer: aprilo e sostituisce questa versione. Salvataggi e impostazioni restano.",
    "APRI LA PAGINA", "Questa copia \xC3\xA8 portatile: scarica la nuova versione dalla pagina della release.",
    "Pi\xC3\xB9 tardi", "%.1f di %.1f MB", "Aggiornamento pronto", "Installa",
    "BENVENUTO",
    "Per giocare serve la tua copia: l'immagine ISO del disco Xbox di Midnight Club 3: DUB Edition Remix, Europa o USA.",
    "AVANTI", "STILE", "Originale \xC3\xA8 il gioco com'era sull'Xbox, Migliorata il meglio che questo port sa mostrare. Potrai cambiarlo quando vuoi nelle impostazioni.",
    "Disco", "Xbox \xC2\xB7 Europa o USA", "nessuno", "Controller", "collegato", "non collegato", "Versione", "Seleziona",
    "Indietro",
    "RIPRENDI", "TORNA AL GIOCO", "IN PAUSA", "Il gioco \xC3\xA8 in pausa. F1 o Esc per tornare.", "USCIRE DAL GIOCO?",
    "I progressi dall'ultimo salvataggio andranno persi.", "ESCI", "Vale dal prossimo avvio del gioco", "Menu in gioco",
    "Contatore FPS", "In un angolo durante il gioco", "Pausa in secondo piano",
    "Apre il menu se cambi finestra", "Riprendi", "Schede", "Gioca",
    "Croce \xC2\xB7 A \xC2\xB7 B \xC2\xB7 LB RB \xC2\xB7 Start", "Controller: muoversi, scegliere, tornare, schede, gioca", "Sfocatura in velocit\xC3\xA0", "Pagine", "Muovi",
    "Croce", "Muovi \xC2\xB7 destra: nella pagina",
    "Scie delle luci",
    "Fari",
    "La luce dei tuoi fari: 100% = come sulla Xbox",
    "Salta i video iniziali", "I loghi Rockstar e l'introduzione, dritto alla schermata del titolo",
    "Schermata legale", "Quella del gioco, come su Xbox, o la stessa con il credito di mc3port in fondo al testo",
    "Riavvio necessario", "Per le modifiche che valgono all'avvio; i progressi non salvati si perdono", "Riavvia ora",
    "HUD", "Quello di mc3port: quadranti ridisegnati, nitidi a ogni risoluzione", "Del gioco", "HD", "Unit\xC3\xA0 di velocit\xC3\xA0",
    "Immagini nitide", "Mappa del radar, icone, lettere e adesivi delle auto ingranditi con bordi puliti",
    "Texture nitide", "Strade, edifici e auto da vicino: ingranditi con bordi puliti (pi\xC3\xB9 memoria grafica)",
    "CHEAT", "Quelli di mc3port, dal menu durante il gioco; e i codici del gioco, da consultare.",
    "Soldi", "Si aggiungono alla carriera: restano quando il gioco salva", "+ 10.000 $", "Codici del gioco",
    "Da scrivere nel menu del gioco, Opzioni > Codici (come li controlla il gioco stesso).",
    "Schermate di caricamento", "Almeno questa durata, per leggerle come sull'Xbox",
    "L'ultima volta il gioco si \xC3\xA8 chiuso per un errore", "mc3port-crash-report.zip \xC3\xA8 pronto da allegare alla segnalazione", "Segnala", "Segnala il crash",
    "RivaTuner (RTSS) pu\xC3\xB2 rallentare molto il gioco", "Se scatta: in RTSS metti mc3.exe su detection level None, o chiudi RTSS",
    "Cartella dei salvataggi", "I tuoi profili. Per un backup copia tutta la cartella xbox_hdd",
    "Cartella delle mod", "File usati al posto di quelli del gioco, con lo stesso percorso",
    "Hai file di una versione precedente", "Sposta salvataggi e impostazioni in Documenti\\mc3port",
    "Spostamento non riuscito: chiudi ci\xC3\xB2 che li usa e riprova", "Sposta",
    "Sposta i tuoi file", "I salvataggi e le impostazioni di una versione precedente sono in una cartella nascosta. Spostali in Documenti\\mc3port, dove sono facili da trovare e copiare. Finch\xC3\xA9 non lo fai, il gioco continua a usarli dove sono.", "Sposta ora", "Pi\xC3\xB9 tardi",
    "VSync", "Acceso: l'immagine non si taglia mai, ma su un PC lento pu\xC3\xB2 scendere a 30 fps",
    "La tua musica",
    "Ancora nessuna playlist. Importa una cartella (ogni sottocartella diventa una playlist) o crea una nuova playlist da alcuni brani.",
    "Converto %zu di %zu: %s", "Salvo", "Qualcosa non \xC3\xA8 andato: %s", "Nuova playlist", "Importa cartella",
    "%zu brani, %s", "Apri", "Indietro", "Aggiungi brani", "Rinomina", "Elimina", "Sicuro?", "OK", "Pagina %d di %d",
    "Precedenti", "Successivi", "Scegli la cartella della musica: ogni sottocartella diventa una playlist",
    "Scegli i brani da aggiungere", "Playlist %d",
    "TORNARE AL LAUNCHER?",
    "Il gioco si chiude e si riapre il launcher, come all'avvio: l\xC3\xAC si cambiano tutte le impostazioni, il disco e la tua musica. I progressi dall'ultimo salvataggio andranno persi.",
    "APRI IL LAUNCHER", "LAUNCHER",
    "MUSICA", "I tuoi brani alla radio del gioco. Crea qui le tue playlist (MP3, FLAC, WAV, WMA, M4A); nel gioco scegline una in Pausa > Opzioni > Opzioni audio, selettore Musica.",
    "Sostieni il progetto", "Gratis, e lo rester\xC3\xA0. Un grazie lo fa andare avanti.",
    // PS2 loading music (loading_music.cpp)
    "Radio personalizzata",
    "Musica dei caricamenti PS2",
    "Impostazioni",
    "Preferenze dei brani",
    "Non installato",
    "Anteprima non riuscita: WAV non supportato o non valido.",
    "Musica dei caricamenti PS2",
    "Brani WAV facoltativi, o i file RAW originali della PS2 (convertiti all'importazione)",
    "Nessuna musica dei caricamenti trovata. Importa i brani RAW o WAV numerati per sbloccare le impostazioni.",
    "%d brani di caricamento su 18 trovati",
    "Volume",
    "Segue anche il volume generale del gioco",
    "Ferma la prova audio",
    "Prova audio",
    "Prova audio non riuscita: WAV non supportato o non valido.",
    "Dissolvenza finale",
    "Secondi prima che la musica finisca",
    "Ordine di riproduzione",
    "Ponderato sblocca le preferenze dei singoli brani",
    "In ordine",
    "Casuale",
    "Ponderato",
    "Importa cartella",
    "Riproduci",
    "Ferma",
    "Cartella non trovata.",
    "Impossibile creare la cartella loading_music.",
    "Importati %d brani (%d gi\xC3\xA0 installati). Suonano dalla prossima schermata di caricamento.",
    "Upscaling", "NVIDIA DLSS: il gioco disegnato pi\xC3\xB9 piccolo e reso nitido alla grandezza dello schermo",
    "Controllo se questa scheda video ha DLSS...", "DLSS richiede una scheda video NVIDIA RTX e il suo driver", "Profilo",
    "Disegnato a %dp, portato a %dp", "Nativo (DLAA)", "Qualit\xC3\xA0", "Bilanciato", "Prestazioni",
    "Vibrazione del controller", "Quanto vibrano i controller: 100% \xC3\xA8 quella del gioco, 0 la spegne",
    "Gamma", "Solo la scena 3D, con gli effetti moderni accesi o spenti: di pi\xC3\xB9 \xC3\xA8 pi\xC3\xB9 chiaro", "Luminosit\xC3\xA0",
    "Solo la scena 3D: di pi\xC3\xB9 schiarisce le parti scure, di meno scurisce",
    "Configurazione automatica", "Applica", "Impostato per questo PC: %s",
    "Il tuo schermo va a %d Hz: consigliati %d", "supersampling", "Dal menu durante il gioco, con una carriera caricata", "Il tuo PC",
};

// Portuguese (Brazil). The game itself has no Portuguese: its own menus stay in English, and are named so here.
const Texts kPortuguese = {
    "JOGAR", "CONFIGURAÇÕES", "CONTROLES", "SOBRE", "SAIR",
    "PRONTO PARA CORRER", "As ruas de San Diego, Atlanta, Detroit e Tóquio esperam por você.", "Disco verificado",
    "Nenhum disco escolhido", "Escolha a imagem do disco (ISO) da sua cópia de Xbox (Europa ou EUA).", "Trocar", "Escolher a ISO",
    "Controle conectado", "Xbox, PlayStation e outros controles", "Nenhum controle", "O teclado também funciona", "Editar",
    "Tela", "Gráficos", "Efeitos", "Jogo", "Áudio",
    "Idioma do jogo", "Textos e vozes do jogo (não há português)", "Como o Windows", "Quadros por segundo", "60 é mais fluido; 30 como no Xbox; 120 para um processador rápido",
    "Volume do jogo", "Música do launcher", "A música de fundo desta tela; 0 desliga",
    "Reverberação", "O eco do jogo nos lugares em que ele o define, como no Xbox",
    "Proporção", "16:9 é o modo widescreen do próprio jogo; 21:9 preenche uma tela mais larga",
    "Campo de visão", "O quanto a câmera vê: 100% é o do próprio jogo", "Modo de janela", "A tela cheia é sem bordas, o Alt+Tab é imediato; Alt+Enter ou F11 durante o jogo",
    "Janela", "Tela cheia",
    "Estilo", "O jogo como era no Xbox", "O melhor que este port consegue mostrar", "Os seus valores, guardados enquanto você testa outro estilo",
    "Original", "Melhorado", "Personalizado",
    "Resolução interna", "Bordas mais suaves, mais trabalho para a placa de vídeo",
    "Filtro de texturas", "Vértices na placa de vídeo", "Mais rápido; desligue só para resolver problemas",
    "Efeitos modernos", "Brilho, nitidez, cor e sombreamento (F10 durante o jogo)", "Sim", "Não",
    "Nitidez", "Brilho das luzes", "Limite do brilho", "Saturação", "Contraste", "Vinheta", "Oclusão de ambiente",
    "Tamanho da oclusão",
    "Teclas do jogo", "Os controles funcionam como são. Escolha aqui as teclas do teclado.", "Tecla? Esc cancela",
    "Restaurar teclas", "Teclas do PC", "Tela cheia sim/não", "Efeitos modernos sim/não", "Menus: mover, escolher, voltar",
    "Controles de PlayStation, Switch e quase todos os outros funcionam, com os botões nas posições do Xbox.",
    "Port nativo não oficial para Windows. Nenhum arquivo do jogo incluído: você precisa da sua cópia.", "Procurando atualizações...",
    "Esta é a versão mais recente", "A versão %s está disponível", "Abre a página da versão; nada é baixado sozinho",
    "Abrir", "Pasta de logs", "Para relatar um problema, anexe mc3port.log", "Relatar um problema",
    "O formulário no GitHub, já preenchido, e o log para anexar", "Atualizar para %s",
    "Midnight Club é uma marca da Take-Two Interactive / Rockstar Games. Este projeto não tem ligação com elas.",
    "Licenças, créditos e como contribuir: no GitHub",
    "Tradução de refresh (versão 3)",
    "Créditos",
    "Atualizar", "Baixa e verifica o instalador; depois você o inicia com um clique",
    "O navegador baixa o instalador: abra-o para atualizar", "Baixando a atualização...",
    "Não foi possível baixar ou verificar a atualização",
    "NOVA VERSÃO", "Saiu o mc3port %s. As novidades:", "ATUALIZAR", "INSTALAR",
    "O launcher fecha e o instalador abre. Seus saves e configurações ficam.",
    "O navegador baixa o instalador: abra-o e ele substitui esta versão. Seus saves e configurações ficam.",
    "ABRIR A PÁGINA", "Esta cópia é portátil: baixe a nova versão na página da versão.",
    "Mais tarde", "%.1f de %.1f MB", "Atualização pronta", "Instalar",
    "BEM-VINDO", "Você precisa da sua cópia: uma imagem de disco (ISO) do Midnight Club 3: DUB Edition Remix de Xbox, Europa ou EUA.",
    "AVANÇAR", "ESTILO", "Original é o jogo como era no Xbox, Melhorado o melhor que este port consegue mostrar. Você pode mudar quando quiser nas configurações.",
    "Disco", "Xbox · Europa ou EUA", "nenhum", "Controle", "conectado", "não conectado", "Versão", "Selecionar", "Voltar",
    "CONTINUAR", "VOLTAR AO JOGO", "PAUSADO", "O jogo está pausado. F1 ou Esc para voltar.", "SAIR DO JOGO?",
    "O progresso desde o último save será perdido.", "SAIR", "Vale a partir do próximo início do jogo", "Menu do jogo",
    "Contador de FPS", "Num canto durante o jogo", "Pausar em segundo plano",
    "Abre o menu quando você troca de janela", "Continuar", "Abas", "Jogar",
    "Direcional · A · B · LB RB · Start", "Controle: mover, escolher, voltar, abas, jogar", "Desfoque de movimento", "Páginas", "Mover", "Direcional",
    "Mover · direita: entrar na página",
    "Rastros das luzes",
    "Far\xC3\xB3is",
    "A luz dos seus far\xC3\xB3is: 100% = como no Xbox",
    "Pular os vídeos iniciais", "Os logos da Rockstar e a introdução, direto para a tela de título",
    "Tela legal", "A do jogo, como no Xbox, ou a mesma com o crédito do mc3port no fim do texto",
    "Reinício necessário", "Para as mudanças que valem no início; o progresso não salvo é perdido", "Reiniciar agora",
    "HUD", "O do mc3port: mostradores redesenhados, nítidos em qualquer resolução", "O do jogo", "HD", "Unidade de velocidade",
    "Imagens nítidas", "Mapa do radar, ícones, letras e adesivos dos carros ampliados com bordas limpas",
    "Texturas nítidas", "Ruas, prédios e carros de perto: ampliados com bordas limpas (mais memória gráfica)",
    "TRAPAÇAS", "As do mc3port, pelo menu durante o jogo; e os códigos do jogo, para consultar.",
    "Dinheiro", "Somado à carreira: fica quando o jogo salva", "+ US$ 10.000", "Códigos do jogo",
    "Digite-os no menu do jogo, Options > Cheat Codes (como o próprio jogo os confere).",
    "Telas de carregamento", "Pelo menos este tempo, para lê-las como no Xbox",
    "O jogo fechou com um erro da última vez", "mc3port-crash-report.zip está pronto para anexar a um relato", "Relatar", "Relatar o erro",
    "O RivaTuner (RTSS) pode deixar o jogo muito lento", "Se travar: no RTSS ponha mc3.exe em detection level None, ou feche o RTSS",
    "Pasta dos saves", "Seus perfis. Para um backup, copie toda a pasta xbox_hdd",
    "Pasta de mods", "Arquivos usados no lugar dos do jogo, pelo mesmo caminho",
    "Você tem arquivos de uma versão anterior", "Mover seus saves e configurações para Documentos\\mc3port",
    "Não foi possível movê-los: feche o que os usa e tente de novo", "Mover",
    "Mover seus arquivos", "Seus saves e configurações de uma versão anterior estão numa pasta oculta. Mova-os para Documentos\\mc3port, onde é fácil encontrá-los e copiá-los. Até lá, o jogo continua a usá-los onde estão.", "Mover agora", "Mais tarde",
    "VSync", "Ligado: a imagem nunca se corta, mas um PC lento pode cair para 30 fps",
    "Sua música",
    "Ainda nenhuma playlist. Importe uma pasta (cada subpasta vira uma playlist) ou crie uma nova playlist com algumas músicas.",
    "Convertendo %zu de %zu: %s", "Salvando", "Algo não funcionou: %s", "Nova playlist", "Importar pasta",
    "%zu músicas, %s", "Abrir", "Voltar", "Adicionar músicas", "Renomear", "Excluir", "Certeza?", "OK", "Página %d de %d",
    "Anteriores", "Próximas", "Escolha a pasta da sua música: cada subpasta vira uma playlist", "Escolha as músicas para adicionar",
    "Playlist %d",
    "VOLTAR AO LAUNCHER?",
    "O jogo fecha e o launcher abre de novo, como no início: lá se mudam todas as configurações, o disco e a sua música. O progresso desde o último save será perdido.",
    "ABRIR O LAUNCHER", "LAUNCHER",
    "MÚSICA", "Suas próprias músicas no rádio do jogo. Crie aqui as suas playlists (MP3, FLAC, WAV, WMA, M4A); no jogo escolha uma em Pause > Options > Audio Options, seletor Music.",
    "Apoie o projeto", "Gratuito, e sempre será. Um obrigado o mantém vivo.",
    // PS2 loading music (loading_music.cpp)
    "Rádio personalizada",
    "Música de carregamento do PS2",
    "Configurações",
    "Preferências das faixas",
    "Não instalada",
    "Falha na prévia: WAV inválido ou não suportado.",
    "Música de carregamento do PS2",
    "Faixas WAV opcionais, ou os arquivos RAW originais do PS2 (convertidos na importação)",
    "Nenhuma música de carregamento encontrada. Importe as faixas RAW ou WAV numeradas para liberar as configurações.",
    "%d de 18 faixas de carregamento encontradas",
    "Volume",
    "Também segue o volume geral do jogo",
    "Parar o teste de áudio",
    "Testar áudio",
    "Falha no teste de áudio: WAV inválido ou não suportado.",
    "Esmaecimento final",
    "Segundos antes de a música terminar",
    "Ordem de reprodução",
    "Ponderada libera as preferências de cada faixa",
    "Em ordem",
    "Aleatória",
    "Ponderada",
    "Importar pasta",
    "Tocar",
    "Parar",
    "Pasta não encontrada.",
    "Não foi possível criar a pasta loading_music.",
    "%d faixas importadas (%d já instaladas). Tocam a partir da próxima tela de carregamento.",
    "Upscaling", "NVIDIA DLSS: o jogo desenhado menor e deixado nítido no tamanho da sua tela",
    "Verificando se esta placa de vídeo tem DLSS...", "O DLSS precisa de uma placa de vídeo NVIDIA RTX e do seu driver", "Perfil",
    "Desenhado em %dp, levado a %dp", "Nativo (DLAA)", "Qualidade", "Equilibrado", "Desempenho",
    "Vibração do controle", "O quanto os controles vibram: 100% é a do próprio jogo, 0 desliga",
    "Gama", "Só a cena 3D, com os efeitos modernos ligados ou desligados: mais é mais claro", "Brilho",
    "Só a cena 3D: mais clareia as partes escuras, menos escurece",
    "Configuração automática", "Aplicar", "Ajustado para este PC: %s",
    "Sua tela vai a %d Hz: recomendado %d", "supersampling", "No menu durante o jogo, com uma carreira carregada", "Seu PC",
};

const Texts kSpanish = {
    "JUGAR", "AJUSTES", "CONTROLES", "ACERCA DE", "SALIR",
    "LISTO PARA CORRER", "Las calles de San Diego, Atlanta, Detroit y Tokio te esperan.", "Disco verificado",
    "Ningún disco elegido", "Elige la imagen del disco (ISO) de tu copia de Xbox (Europa o EE. UU.).", "Cambiar", "Elegir la ISO",
    "Mando conectado", "Mandos de Xbox, PlayStation y otros", "Ningún mando", "El teclado también funciona", "Editar",
    "Pantalla", "Gráficos", "Efectos", "Juego", "Audio",
    "Idioma del juego", "Textos y voces del juego", "Como Windows", "Fotogramas por segundo", "60 es más fluido; 30 como en Xbox; 120 para un procesador rápido",
    "Volumen del juego", "Música del launcher", "La música de fondo de esta pantalla; 0 la apaga",
    "Reverberación", "El eco del juego en los lugares donde lo pone, como en la Xbox",
    "Relación de aspecto", "16:9 es el modo panorámico del propio juego; 21:9 llena una pantalla más ancha",
    "Campo de visión", "Cuánto ve la cámara: 100% es el del propio juego", "Modo de ventana", "La pantalla completa es sin bordes, Alt+Tab es inmediato; Alt+Intro o F11 mientras juegas",
    "Ventana", "Pantalla completa",
    "Estilo", "El juego como era en Xbox", "Lo mejor que este port puede mostrar", "Tus valores, guardados aunque pruebes otro estilo",
    "Original", "Mejorado", "Personalizado",
    "Resolución interna", "Bordes más suaves, más trabajo para la tarjeta gráfica",
    "Filtro de texturas", "Vértices en la tarjeta gráfica", "Más rápido; apágalo solo para resolver problemas",
    "Efectos modernos", "Resplandor, nitidez, color y sombreado (F10 mientras juegas)", "Sí", "No",
    "Nitidez", "Resplandor de las luces", "Umbral del resplandor", "Saturación", "Contraste", "Viñeta", "Oclusión ambiental",
    "Tamaño de la oclusión",
    "Teclas del juego", "Los mandos funcionan tal como son. Elige aquí las teclas del teclado.", "¿Tecla? Esc cancela",
    "Restaurar teclas", "Teclas del PC", "Pantalla completa sí/no", "Efectos modernos sí/no", "Menús: moverse, elegir, volver",
    "Los mandos de PlayStation, Switch y casi todos los demás funcionan, con los botones en las posiciones de Xbox.",
    "Port nativo no oficial para Windows. No incluye archivos del juego: necesitas tu copia.", "Buscando actualizaciones...",
    "Esta es la última versión", "La versión %s está disponible", "Abre la página de la versión; nada se descarga solo",
    "Abrir", "Carpeta de registros", "Para informar de un problema, adjunta mc3port.log", "Informar de un problema",
    "El formulario en GitHub, ya rellenado, y el registro para adjuntar", "Actualizar a %s",
    "Midnight Club es una marca de Take-Two Interactive / Rockstar Games. Este proyecto no está afiliado a ellas.",
    "Licencias, créditos y cómo contribuir: en GitHub",
    "Traducido por refresh (versión 3)",
    "Créditos",
    "Actualizar", "Descarga y comprueba el instalador; luego lo inicias con un clic",
    "El navegador descarga el instalador: ábrelo para actualizar", "Descargando la actualización...",
    "No se pudo descargar o comprobar la actualización",
    "NUEVA VERSIÓN", "Ha salido mc3port %s. Las novedades:", "ACTUALIZAR", "INSTALAR",
    "El launcher se cierra y se abre el instalador. Tus partidas y ajustes se quedan.",
    "El navegador descarga el instalador: ábrelo y sustituye esta versión. Tus partidas y ajustes se quedan.",
    "ABRIR LA PÁGINA", "Esta copia es portátil: descarga la nueva versión desde la página de la versión.",
    "Más tarde", "%.1f de %.1f MB", "Actualización lista", "Instalar",
    "BIENVENIDO", "Necesitas tu copia: una imagen de disco (ISO) de Midnight Club 3: DUB Edition Remix de Xbox, Europa o EE. UU.",
    "SIGUIENTE", "ESTILO", "Original es el juego como era en Xbox, Mejorado lo mejor que este port puede mostrar. Puedes cambiarlo cuando quieras en los ajustes.",
    "Disco", "Xbox · Europa o EE. UU.", "ninguno", "Mando", "conectado", "no conectado", "Versión", "Elegir", "Volver",
    "CONTINUAR", "VOLVER AL JUEGO", "EN PAUSA", "El juego está en pausa. F1 o Esc para volver.", "¿SALIR DEL JUEGO?",
    "Se perderá el progreso desde la última partida guardada.", "SALIR", "Se aplica la próxima vez que empiece el juego", "Menú del juego",
    "Contador de FPS", "En una esquina mientras juegas", "Pausa en segundo plano",
    "Abre el menú cuando cambias de ventana", "Continuar", "Pestañas", "Jugar",
    "Cruceta · A · B · LB RB · Start", "Mando: moverse, elegir, volver, pestañas, jugar", "Desenfoque de movimiento", "Páginas", "Mover", "Cruceta",
    "Mover · derecha: entrar en la página",
    "Estelas de las luces",
    "Faros",
    "La luz de tus faros: 100% = como en la Xbox",
    "Saltar los vídeos iniciales", "Los logotipos de Rockstar y la introducción, directo a la pantalla de título",
    "Pantalla legal", "La del juego, como en Xbox, o la misma con el crédito de mc3port al final del texto",
    "Hace falta reiniciar", "Para los cambios que se aplican al empezar; se pierde el progreso no guardado", "Reiniciar ahora",
    "HUD", "El de mc3port: indicadores redibujados, nítidos a cualquier resolución", "El del juego", "HD", "Unidad de velocidad",
    "Imágenes nítidas", "El mapa del radar, iconos, letras y pegatinas de los coches ampliados con bordes limpios",
    "Texturas nítidas", "Calles, edificios y coches de cerca: ampliados con bordes limpios (más memoria gráfica)",
    "TRUCOS", "Los de mc3port, desde el menú durante el juego; y los códigos del juego, para consultar.",
    "Dinero", "Se suma a la carrera: se queda cuando el juego guarda", "+ 10.000 $", "Códigos del juego",
    "Escríbelos en el menú del juego, en las opciones de trucos (tal como los comprueba el propio juego).",
    "Pantallas de carga", "Al menos este tiempo, para leerlas como en Xbox",
    "La última vez el juego se cerró por un error", "mc3port-crash-report.zip está listo para adjuntar a un informe", "Informar", "Informar del error",
    "RivaTuner (RTSS) puede ralentizar mucho el juego", "Si da tirones: en RTSS pon mc3.exe en detection level None, o cierra RTSS",
    "Carpeta de partidas", "Tus perfiles. Para una copia de seguridad, copia toda la carpeta xbox_hdd",
    "Carpeta de mods", "Archivos usados en lugar de los del juego, por la misma ruta",
    "Tienes archivos de una versión anterior", "Mover tus partidas y ajustes a Documentos\\mc3port",
    "No se pudieron mover: cierra lo que los usa y vuelve a intentarlo", "Mover",
    "Mover tus archivos", "Tus partidas y ajustes de una versión anterior están en una carpeta oculta. Muévelos a Documentos\\mc3port, donde es fácil encontrarlos y copiarlos. Hasta entonces, el juego sigue usándolos donde están.", "Mover ahora", "Más tarde",
    "VSync", "Activado: la imagen nunca se corta, pero un PC lento puede bajar a 30 fps",
    "Tu música",
    "Todavía no hay listas. Importa una carpeta (cada subcarpeta se convierte en una lista) o crea una lista nueva con algunas canciones.",
    "Convirtiendo %zu de %zu: %s", "Guardando", "Algo no ha funcionado: %s", "Nueva lista", "Importar carpeta",
    "%zu canciones, %s", "Abrir", "Volver", "Añadir canciones", "Renombrar", "Eliminar", "¿Seguro?", "OK", "Página %d de %d",
    "Anteriores", "Siguientes", "Elige la carpeta de tu música: cada subcarpeta se convierte en una lista", "Elige las canciones para añadir",
    "Lista %d",
    "¿VOLVER AL LAUNCHER?",
    "El juego se cierra y el launcher se abre de nuevo, como al empezar: allí se cambian todos los ajustes, el disco y tu música. Se perderá el progreso desde la última partida guardada.",
    "ABRIR EL LAUNCHER", "LAUNCHER",
    "MÚSICA", "Tus propias canciones en la radio del juego. Crea aquí tus listas (MP3, FLAC, WAV, WMA, M4A); en el juego elige una en Pausa > Opciones > Opciones de audio, el selector de música.",
    "Apoya el proyecto", "Gratis, y siempre lo será. Un gracias lo mantiene vivo.",
    // PS2 loading music (loading_music.cpp)
    "Radio personalizada",
    "Música de carga de PS2",
    "Ajustes",
    "Preferencias de pistas",
    "No instalada",
    "Falló la vista previa: WAV no compatible o no válido.",
    "Música de carga de PS2",
    "Pistas WAV opcionales, o los archivos RAW originales de PS2 (convertidos al importar)",
    "No se encontró música de carga. Importa las pistas RAW o WAV numeradas para desbloquear los ajustes.",
    "%d de 18 pistas de carga encontradas",
    "Volumen",
    "También sigue el volumen general del juego",
    "Detener la prueba de audio",
    "Probar audio",
    "Falló la prueba de audio: WAV no compatible o no válido.",
    "Desvanecimiento final",
    "Segundos antes de que termine la música",
    "Orden de reproducción",
    "Ponderado desbloquea las preferencias de cada pista",
    "En orden",
    "Aleatorio",
    "Ponderado",
    "Importar carpeta",
    "Reproducir",
    "Detener",
    "Carpeta no encontrada.",
    "No se pudo crear la carpeta loading_music.",
    "%d pistas importadas (%d ya instaladas). Suenan desde la próxima pantalla de carga.",
    "Escalado", "NVIDIA DLSS: el juego dibujado más pequeño y nítido al tamaño de tu pantalla",
    "Comprobando si esta tarjeta gráfica tiene DLSS...", "DLSS necesita una tarjeta gráfica NVIDIA RTX y su controlador", "Perfil",
    "Dibujado a %dp, llevado a %dp", "Nativo (DLAA)", "Calidad", "Equilibrado", "Rendimiento",
    "Vibración del mando", "Cuánto vibran los mandos: 100% es la del propio juego, 0 la apaga",
    "Gamma", "Solo la escena 3D, con los efectos modernos activados o no: más es más claro", "Brillo",
    "Solo la escena 3D: más aclara las partes oscuras, menos oscurece",
    "Configuración automática", "Aplicar", "Ajustado para este PC: %s",
    "Tu pantalla va a %d Hz: se recomiendan %d", "supersampling", "En el menú durante el juego, con una carrera cargada", "Tu PC",
};

// The launcher's language: Windows', or MC3_LAUNCHER_LANGUAGE=en|it|pt|es for test screenshots.
const Texts& T() {
    static const Texts& texts = [] () -> const Texts& {
        char forced[8] = {};
        WORD language = PRIMARYLANGID(GetUserDefaultUILanguage());
        if (GetEnvironmentVariableA("MC3_LAUNCHER_LANGUAGE", forced, sizeof(forced))) {
            language = !std::strcmp(forced, "it") ? LANG_ITALIAN : !std::strcmp(forced, "pt") ? LANG_PORTUGUESE
                     : !std::strcmp(forced, "es") ? LANG_SPANISH : LANG_ENGLISH;
        }
        return language == LANG_ITALIAN ? kItalian : language == LANG_PORTUGUESE ? kPortuguese
             : language == LANG_SPANISH ? kSpanish : kEnglish;
    }();
    return texts;
}

// For the few texts kept in tables beside their item (cheat codes, keys): the one in the launcher's language.
const char* in_language(const char* english, const char* italian, const char* portuguese, const char* spanish) {
    const Texts& texts = T();
    return &texts == &kItalian ? italian : &texts == &kPortuguese ? portuguese : &texts == &kSpanish ? spanish : english;
}

// --- your music (custom soundtracks, soundtracks.cpp) ---

std::filesystem::path music_folder() {
    return data_directory() / "xbox_hdd" / "Partition1" / "TDATA" / "FFFE0000" / "MUSIC";
}

// The playlists, and the change being made to them on a thread of its own (conversions take a while).
struct MusicState {
    std::mutex mutex;
    bool loaded = false, running = false, saving = false, stop = false;
    size_t done = 0, total = 0;
    std::string file, problem;  // the file being converted; what did not work (UTF-8)
    std::vector<MusicPlaylist> playlists;
    std::thread worker;
};
MusicState g_music;

std::string utf8(const std::wstring& text) {
    std::string out(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr,
                                        nullptr),
                    '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()),
                        nullptr, nullptr);
    return out;
}

std::wstring wide(const std::string& text) {
    std::wstring out(MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()));
    return out;
}

using MusicChange = std::function<std::string(std::vector<MusicPlaylist>&)>;

// Progress of the files `offset` and on, out of `total`; false once the launcher closes.
std::function<bool(size_t, size_t, const std::wstring&)> music_progress(size_t offset, size_t total) {
    return [offset, total](size_t done, size_t, const std::wstring& file) {
        std::lock_guard<std::mutex> lock(g_music.mutex);
        g_music.done = offset + done, g_music.total = total, g_music.file = utf8(file);
        return !g_music.stop;
    };
}

// `change` gets a copy of the playlists (and returns what did not work), which is then saved and MUSIC read again. One
// change at a time; none while one runs.
void change_music(MusicChange change) {
    std::vector<MusicPlaylist> playlists;
    {
        std::lock_guard<std::mutex> lock(g_music.mutex);
        if (g_music.running) return;
        if (g_music.worker.joinable()) g_music.worker.join();  // finished: running is false
        g_music.running = true;
        g_music.saving = false;
        g_music.done = g_music.total = 0;
        g_music.file.clear(), g_music.problem.clear();
        playlists = g_music.playlists;
    }
    g_music.worker = std::thread([change = std::move(change), playlists = std::move(playlists)]() mutable {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        std::string problem = change(playlists);
        {
            std::lock_guard<std::mutex> lock(g_music.mutex);
            g_music.saving = true;
        }
        const std::string saved = save_music(music_folder(), playlists);
        if (!saved.empty()) problem = saved;
        std::vector<MusicPlaylist> loaded = load_music(music_folder());
        if (SUCCEEDED(com)) CoUninitialize();
        size_t songs = 0;
        for (const MusicPlaylist& playlist : loaded) songs += playlist.songs.size();
        log_line("music: %zu playlists, %zu songs%s%s", loaded.size(), songs, problem.empty() ? "" : "; ", problem.c_str());
        std::lock_guard<std::mutex> lock(g_music.mutex);
        g_music.playlists = std::move(loaded);
        g_music.problem = problem;
        g_music.running = false;
    });
}

// When the launcher closes: a conversion stops after its file, and what is converted is saved.
void finish_music() {
    {
        std::lock_guard<std::mutex> lock(g_music.mutex);
        g_music.stop = true;
    }
    if (g_music.worker.joinable()) g_music.worker.join();
    g_music.stop = false;
}

// Converts `files` into a playlist: the one at `index`, or a new one after the others (index past them).
MusicChange add_songs_change(std::vector<std::filesystem::path> files, size_t index) {
    return [files = std::move(files), index](std::vector<MusicPlaylist>& playlists) -> std::string {
        if (index >= playlists.size()) {
            if (playlists.size() >= kMaxSoundtracks) return "at most 100 playlists";
            int number = 1;  // "Playlist N", the first N no playlist has
            for (bool taken = true; taken; ) {
                char name[32];
                std::snprintf(name, sizeof(name), T().music_new_name, number);
                taken = false;
                for (const MusicPlaylist& playlist : playlists) taken |= playlist.name == wide(name);
                if (taken) ++number;
                else playlists.push_back({wide(name), {}});
            }
        }
        MusicPlaylist& playlist = index < playlists.size() ? playlists[index] : playlists.back();
        return import_songs(files, music_folder(), playlist, music_progress(0, files.size())).error;
    };
}

// A folder: each subfolder a playlist, its own files one more, after the playlists there are.
MusicChange import_folder_change(std::filesystem::path source) {
    return [source = std::move(source)](std::vector<MusicPlaylist>& playlists) -> std::string {
        const auto plan = folder_playlists(source);
        size_t total = 0, offset = 0;
        for (const auto& [name, files] : plan) total += files.size();
        if (!total) return "no audio files (MP3, FLAC, WAV, WMA, M4A) in " + utf8(source.filename().wstring());
        std::string problem;
        for (const auto& [name, files] : plan) {
            if (playlists.size() >= kMaxSoundtracks) return "at most 100 playlists";
            MusicPlaylist playlist{name.substr(0, kSoundtrackNameLength), {}};
            const MusicImport import = import_songs(files, music_folder(), playlist, music_progress(offset, total));
            offset += files.size();
            if (problem.empty()) problem = import.error;
            if (!playlist.songs.empty()) playlists.push_back(std::move(playlist));
        }
        return problem;
    };
}

// The open dialog for a folder (folder) or audio files (several at once); nothing when closed.
std::vector<std::filesystem::path> ask_for_music(HWND owner, bool folder) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::vector<std::filesystem::path> chosen;
    ComPtr<IFileOpenDialog> dialog;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
        DWORD options = 0;
        dialog->GetOptions(&options);
        dialog->SetOptions(options | FOS_FORCEFILESYSTEM | (folder ? FOS_PICKFOLDERS : FOS_ALLOWMULTISELECT | FOS_FILEMUSTEXIST));
        dialog->SetTitle(wide(folder ? T().music_dialog : T().music_files_dialog).c_str());
        if (!folder) {
            const COMDLG_FILTERSPEC filter{L"Audio (MP3, FLAC, WAV, WMA, M4A)", L"*.mp3;*.flac;*.wav;*.wma;*.m4a;*.aac"};
            dialog->SetFileTypes(1, &filter);
        }
        ComPtr<IShellItemArray> items;
        DWORD count = 0;
        if (SUCCEEDED(dialog->Show(owner)) && SUCCEEDED(dialog->GetResults(&items)) && SUCCEEDED(items->GetCount(&count))) {
            for (DWORD i = 0; i < count; ++i) {
                ComPtr<IShellItem> item;
                PWSTR path = nullptr;
                if (SUCCEEDED(items->GetItemAt(i, &item)) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                    chosen.emplace_back(path);
                    CoTaskMemFree(path);
                }
            }
        }
    }
    if (SUCCEEDED(com)) CoUninitialize();
    std::sort(chosen.begin(), chosen.end());
    return chosen;
}

// Validate WAV header before copying. The playback loader performs full RIFF validation later.
bool loading_wave_header(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    char header[12]{};
    return in.read(header, sizeof(header)) && !std::memcmp(header, "RIFF", 4) && !std::memcmp(header + 8, "WAVE", 4) &&
           std::filesystem::file_size(path) <= 32 * 1024 * 1024;
}

// The original PS2 loading-screen RAW files are headerless 24 kHz mono PCM16 LE.
// A RAW file cannot prove its own encoding; reject invalid sizes before importing.
bool loading_raw_size(const std::filesystem::path& path, uint32_t& bytes) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size < 2 || size > 32u * 1024u * 1024u - 44u || (size & 1u)) return false;
    bytes = static_cast<uint32_t>(size);
    return true;
}

// Stream RAW samples into a standard 44-byte PCM WAV; no full-file allocation.
bool install_loading_raw(const std::filesystem::path& source, const std::filesystem::path& target) {
    uint32_t bytes = 0;
    if (!loading_raw_size(source, bytes)) return false;
    std::ifstream in(source, std::ios::binary);
    if (!in) return false;
    // Use exclusive creation to preserve the existing no-overwrite behavior.
    HANDLE out = CreateFileW(target.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) return false;
    auto write = [&](const void* data, DWORD size) {
        DWORD written = 0;
        return WriteFile(out, data, size, &written, nullptr) && written == size;
    };
    auto put16 = [](uint8_t* p, uint16_t v) { p[0] = uint8_t(v); p[1] = uint8_t(v >> 8); };
    auto put32 = [](uint8_t* p, uint32_t v) {
        for (int i = 0; i < 4; ++i) p[i] = uint8_t(v >> (i * 8));
    };
    uint8_t header[44]{};
    std::memcpy(header, "RIFF", 4); put32(header + 4, bytes + 36);
    std::memcpy(header + 8, "WAVEfmt ", 8); put32(header + 16, 16);
    put16(header + 20, 1); put16(header + 22, 1); put32(header + 24, 24000);
    put32(header + 28, 48000); put16(header + 32, 2); put16(header + 34, 16);
    std::memcpy(header + 36, "data", 4); put32(header + 40, bytes);
    bool ok = write(header, sizeof(header));
    std::array<char, 64 * 1024> buffer{};
    uint32_t remaining = bytes;
    while (ok && remaining) {
        const auto amount = static_cast<std::streamsize>(std::min<uint32_t>(remaining, static_cast<uint32_t>(buffer.size())));
        if (!in.read(buffer.data(), amount)) { ok = false; break; }
        ok = write(buffer.data(), static_cast<DWORD>(amount));
        remaining -= static_cast<uint32_t>(amount);
    }
    if (!CloseHandle(out)) ok = false;
    if (!ok) { std::error_code ec; std::filesystem::remove(target, ec); }
    return ok;
}

std::filesystem::path loading_music_directory() {
    return data_directory() / "loading_music";
}

std::string install_loading_folder(const std::filesystem::path& folder) {
    std::error_code ec;
    if (!std::filesystem::is_directory(folder, ec)) return T().ps2_folder_missing;
    std::array<std::filesystem::path, 18> found_wav{}, found_raw{};
    size_t scanned = 0;
    for (std::filesystem::recursive_directory_iterator it(folder, std::filesystem::directory_options::skip_permission_denied, ec), end;
         it != end && !ec && scanned < 4096; it.increment(ec), ++scanned) {
        if (it.depth() > 4) { it.disable_recursion_pending(); continue; }
        if (!it->is_regular_file(ec) || it->is_symlink(ec)) continue;
        auto name = it->path().filename().wstring();
        for (wchar_t& letter : name) letter = static_cast<wchar_t>(std::towlower(letter));  // 1.RAW, 1.WAV: as tools for the PS2 disc name them
        for (int n = 1; n <= 18; ++n) {
            if (name == std::to_wstring(n) + L".wav" && loading_wave_header(it->path())) found_wav[n - 1] = it->path();
            else if (name == std::to_wstring(n) + L".raw") {
                uint32_t bytes = 0;
                if (loading_raw_size(it->path(), bytes)) found_raw[n - 1] = it->path();
            }
        }
    }
    const auto dest = loading_music_directory();
    std::filesystem::create_directories(dest, ec);
    if (ec) return T().ps2_create_folder_failed;
    int copied = 0, existing = 0;
    for (int n = 1; n <= 18; ++n) {
        if (found_wav[n - 1].empty() && found_raw[n - 1].empty()) continue;
        const auto target = dest / (std::to_wstring(n) + L".wav");
        if (std::filesystem::exists(target, ec)) { ++existing; continue; } // Never overwrite silently.
        if (!found_wav[n - 1].empty()) {
            if (std::filesystem::copy_file(found_wav[n - 1], target, std::filesystem::copy_options::none, ec)) ++copied;
        } else if (install_loading_raw(found_raw[n - 1], target)) ++copied;
        ec.clear();
    }
    char result[160];
    std::snprintf(result, sizeof(result), T().ps2_import_result, copied, existing);
    return result;
}

// --- colours ---

constexpr ImU32 kRed = IM_COL32(227, 38, 47, 255), kRedDark = IM_COL32(158, 13, 21, 255);
constexpr ImU32 kInk = IM_COL32(242, 241, 238, 255), kDim = IM_COL32(163, 163, 168, 255);
constexpr ImU32 kGreen = IM_COL32(110, 227, 110, 255), kAmber = IM_COL32(255, 178, 30, 255);
constexpr ImU32 kChrome = IM_COL32(217, 218, 223, 255);

float g_alpha = 1;  // the current element's fade

// The launcher's widgets are invisible buttons drawn by hand; ImGui leaves those out of keyboard and controller
// navigation unless asked.
constexpr ImGuiButtonFlags kNavigable = ImGuiButtonFlags_EnableNav;

ImU32 fade(ImU32 colour, float alpha = 1) {
    const float a = static_cast<float>((colour >> IM_COL32_A_SHIFT) & 0xFF) * std::clamp(alpha * g_alpha, 0.0f, 1.0f);
    return (colour & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a) << IM_COL32_A_SHIFT);
}
// Never inlined: in Launcher::tabs the release's compiler (MSVC 14.44, x86) kept t on a stack aligned to 8 bytes and read
// it with an instruction that needs 16, so opening Settings crashed (tools/check_stack_alignment.ps1 looks for it).
__declspec(noinline) ImU32 mix(ImU32 a, ImU32 b, float t) {
    return ImGui::ColorConvertFloat4ToU32(ImLerp(ImGui::ColorConvertU32ToFloat4(a), ImGui::ColorConvertU32ToFloat4(b), t));
}
float ease_out(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return 1 - (1 - t) * (1 - t) * (1 - t);
}

// Everything scales with the window, designed on 1600x900: by its height, unless the logo, the menu and the page's
// column (1230 design px side by side) need a smaller size to fit its width. Below 0.65 text would be too small to
// read (very small windows crop).
float launcher_scale(float width, float height) { return std::max(0.65f, std::min(width / 1230.0f, height / 900.0f)); }

bool g_confirming = false;  // a confirmation is up: the menu, the page and the bar under it take no input

// Any of keys pressed this frame (with key repeat).
bool key_pressed(std::initializer_list<ImGuiKey> keys) {
    if (g_confirming) return false;
    for (const ImGuiKey key : keys) {
        if (ImGui::IsKeyPressed(key)) return true;
    }
    return false;
}

// Held keys repeat at a menu's pace (0.4 s, then every 0.15 s), not ImGui's 20 a second.
bool menu_key_pressed(std::initializer_list<ImGuiKey> keys) {
    if (g_confirming) return false;
    for (const ImGuiKey key : keys) {
        if (ImGui::GetKeyPressedAmount(key, 0.4f, 0.15f) > 0) return true;
    }
    return false;
}

// --- shared state with the window thread ---

// ImGui's input queue is filled by the window thread. Recursive: ImGui's own calls (SetCapture on a click) send
// messages straight back into window_hook on the same thread.
std::recursive_mutex g_ui_mutex;
std::atomic<int> g_captured_key{0};    // the key pressed while rebinding (0: none)
std::atomic<bool> g_capturing{false};

bool window_hook(HWND window, UINT message, WPARAM wparam, LPARAM lparam, LRESULT* result) {
    if (g_capturing && (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)) {
        g_captured_key = wparam == VK_ESCAPE ? -1 : key_from_message(wparam, lparam);  // Esc cancels
        g_capturing = false;
        *result = 0;
        return true;
    }
    std::lock_guard<std::recursive_mutex> lock(g_ui_mutex);
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(window, message, wparam, lparam)) {
        *result = 1;
        return true;
    }
    return false;
}

std::string key_name(int virtual_key) {
    // Short names for the keys Windows spells out at length ("BARRA SPAZIATRICE", "Freccia SINISTRA").
    switch (virtual_key) {
        case VK_UP: return "\xE2\x86\x91";
        case VK_DOWN: return "\xE2\x86\x93";
        case VK_LEFT: return "\xE2\x86\x90";
        case VK_RIGHT: return "\xE2\x86\x92";
        case VK_SPACE: return in_language("Space", "Spazio", "Espaço", "Espacio");
        case VK_RETURN: return in_language("Enter", "Invio", "Enter", "Intro");
        case VK_BACK: return "Backspace";
        case VK_LSHIFT: case VK_RSHIFT: return "Shift";
        case VK_LCONTROL: case VK_RCONTROL: return "Ctrl";
        default: break;
    }
    UINT scan = MapVirtualKeyW(static_cast<UINT>(virtual_key), MAPVK_VK_TO_VSC_EX);
    switch (virtual_key) {
        case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_INSERT: case VK_DELETE: case VK_HOME:
        case VK_END: case VK_PRIOR: case VK_NEXT: case VK_RCONTROL: case VK_RMENU: case VK_DIVIDE: case VK_NUMLOCK:
            scan |= 0x100;
            break;
        default: break;
    }
    wchar_t name[64] = {};
    const int length = GetKeyNameTextW(static_cast<LONG>(((scan & 0xFF) << 16) | ((scan & 0x100) ? (1 << 24) : 0)), name, 64);
    if (length <= 0) return "?";
    char utf8[192] = {};
    WideCharToMultiByte(CP_UTF8, 0, name, length, utf8, sizeof(utf8) - 1, nullptr, nullptr);
    return utf8;
}

// --- update check (background thread) ---

struct UpdateCheck {
    std::mutex mutex;
    int state = 0;  // 0 checking, 1 up to date, 2 newer found, 3 failed (shown as nothing)
    std::string version, url;
    std::string setup_url, sums_url;  // the release's installer and SHA256SUMS, if it has them
    bool can_install = false;         // this program is signed: a downloaded installer can be compared with it
    int download = 0;                 // 0 none, 1 downloading, 2 verified (the player installs it), 3 failed
    uint64_t received = 0, size = 0;  // of the installer, while it downloads
    std::atomic<bool> cancel{false};  // the launcher closes
    std::filesystem::path setup_file;
    std::vector<std::string> points;  // what is new, from the release's notes
};

// MC3_UPDATE_TEST=<version>: test runs of the update notice, as an installed copy of that version.
const char* update_test() {
    static char version[32] = {};
    static const bool set = GetEnvironmentVariableA("MC3_UPDATE_TEST", version, sizeof(version)) > 0;
    return set ? version : nullptr;
}

std::filesystem::path program_file() {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return exe;
}

std::string update_get(const std::string& url, const wchar_t* headers, unsigned long* status,
                       const std::function<bool(uint64_t, uint64_t)>& progress = nullptr) {
    const std::string version = MC3PORT_VERSION;
    const std::wstring agent = L"mc3port/" + std::wstring(version.begin(), version.end());
    return https_get(std::wstring(url.begin(), url.end()), agent.c_str(), headers, status, progress);
}

void check_for_updates(UpdateCheck* check) {
    const std::string latest = std::string("https://api.github.com/repos/") + kRepository + "/releases/latest";
    unsigned long status = 0;
    const std::string body = update_get(latest, L"Accept: application/vnd.github+json\r\n", &status);
    const std::string tag = json_text(body, "tag_name"), url = json_text(body, "html_url");
    const bool newer = !tag.empty() &&
                       version_numbers(tag) > version_numbers(update_test() ? update_test() : MC3PORT_VERSION);
    const bool can_install = newer && (update_test() || !file_publisher(program_file()).empty());
    std::lock_guard<std::mutex> lock(check->mutex);
    if (tag.empty()) {
        check->state = 3;
        log_line("launcher: update check: no answer (HTTP %lu)", status);
        return;
    }
    check->state = newer ? 2 : 1;
    check->version = tag;
    check->can_install = can_install;
    check->url = release_link(url, kRepository, "tag/") ? url : std::string("https://github.com/") + kRepository + "/releases";
    const std::string marker = "\"browser_download_url\":\"";
    for (size_t at = body.find(marker); at != std::string::npos; at = body.find(marker, at + 1)) {
        const size_t start = at + marker.size(), end = body.find('"', start);
        const std::string asset = body.substr(start, end - start);
        if (!release_link(asset, kRepository, "download/")) continue;
        if (asset.size() > 10 && asset.compare(asset.size() - 10, 10, "-setup.exe") == 0) check->setup_url = asset;
        if (asset.size() > 10 && asset.compare(asset.size() - 10, 10, "SHA256SUMS") == 0) check->sums_url = asset;
    }
    check->points = release_points(json_text(body, "body"), 6);
    log_line("launcher: latest release %s (%s)", tag.c_str(), newer ? "newer" : "not newer");
}

// Downloads the release's SHA256SUMS and installer. Only an installer whose hash the list has and whose signature is
// this program's publisher's is kept, in %TEMP%\mc3port-update, and the player starts it (install_update): mc3port
// never runs it by itself.
void download_update(UpdateCheck* check) {
    std::string setup_url, sums_url;
    {
        std::lock_guard<std::mutex> lock(check->mutex);
        setup_url = check->setup_url;
        sums_url = check->sums_url;
    }
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    const std::string name = setup_url.substr(setup_url.rfind('/') + 1);
    unsigned long sums_status = 0, setup_status = 0;
    const std::string sums = update_get(sums_url, nullptr, &sums_status);
    const std::string installer =
        sums.empty() ? std::string()
                     : update_get(setup_url, nullptr, &setup_status, [check](uint64_t received, uint64_t size) {
                           std::lock_guard<std::mutex> lock(check->mutex);
                           check->received = received, check->size = size;
                           return !check->cancel;
                       });
    const char* why = nullptr;
    const std::filesystem::path setup = save_installer(
        installer, sums, name, std::filesystem::path(temp) / "mc3port-update",
        [](const std::filesystem::path& file) { return same_publisher(file, program_file()); }, &why);
    if (why) {
        log_line("launcher: update %s refused: %s (HTTP %lu for SHA256SUMS, %lu for the installer)", name.c_str(), why,
                 sums_status, setup_status);
    } else {
        log_line("launcher: update %s downloaded and verified", name.c_str());
    }
    std::lock_guard<std::mutex> lock(check->mutex);
    check->download = why ? 3 : 2;
    check->setup_file = setup;
}

// --- the background: the disc's artwork, crossfading with a slow zoom, graded towards the game's menus ---

constexpr char kBackgroundShader[] = R"(
cbuffer Background : register(b0) {
    float4 a_rect;   // uv offset (xy) and scale (zw) of picture A
    float4 b_rect;
    float4 params;   // x: weight of B, y: 1 with the disc's pictures, 2 with the player's own, z: time, w: screen aspect
};
Texture2D picture_a : register(t0);
Texture2D picture_b : register(t1);
SamplerState linear_clamp : register(s0);
struct Output { float4 position : SV_Position; float2 uv : TEXCOORD0; };
Output vs(uint id : SV_VertexID) {
    Output o;
    const float2 t = float2((id << 1) & 2, id & 2);
    o.position = float4(t * float2(2, -2) + float2(-1, 1), 0, 1);
    o.uv = t;
    return o;
}
// A point of the picture over black: the disc's artwork has cut-out shapes whose transparent texels hold any colour
// (white blotches when drawn as they are).
float3 at(Texture2D picture, float2 uv) {
    const float4 s = picture.Sample(linear_clamp, uv);
    return s.rgb * s.a;
}
// The artwork is small: its blocks would show on a big screen, so each point is a little of its neighbours.
float3 soft(Texture2D picture, float2 uv) {
    float width, height;
    picture.GetDimensions(width, height);
    const float2 d = 1.25 / float2(width, height);
    float3 c = at(picture, uv) * 0.25;
    c += (at(picture, uv + float2(d.x, 0)) + at(picture, uv - float2(d.x, 0)) + at(picture, uv + float2(0, d.y)) +
          at(picture, uv - float2(0, d.y))) * 0.125;
    c += (at(picture, uv + d) + at(picture, uv - d) + at(picture, uv + float2(d.x, -d.y)) + at(picture, uv - float2(d.x, -d.y))) *
         0.0625;
    return c;
}
float3 grade(float3 c, float colour) {
    const float luma = dot(c, float3(0.299, 0.587, 0.114));
    c = lerp(luma.xxx, c, colour);
    return saturate((c - 0.5) * 1.1 + 0.5) * 0.95;
}
float4 ps(Output i) : SV_Target {
    const float2 uv = i.uv;
    float3 c;
    if (params.y > 0.5) {
        const float colour = params.y > 1.5 ? 0.85 : 0.45;  // the player's own keep most of their colour
        const float3 a = grade(soft(picture_a, a_rect.xy + uv * a_rect.zw), colour);
        const float3 b = grade(soft(picture_b, b_rect.xy + uv * b_rect.zw), colour);
        c = lerp(a, b, params.x);
    } else {
        c = lerp(float3(0.03, 0.03, 0.035), float3(0.085, 0.08, 0.08), uv.y);
        const float2 d = (uv - float2(0.74, 0.86)) * float2(params.w, 1);
        c += float3(0.42, 0.035, 0.045) * exp(-dot(d, d) * 5.0) * (0.85 + 0.15 * sin(params.z * 0.7));
    }
    const float3 ink = float3(0.024, 0.024, 0.027);
    float left = 1 - smoothstep(0.0, 0.66, uv.x);
    c = lerp(c, ink, 0.3 + 0.67 * left);
    c = lerp(c, ink, (1 - smoothstep(0.0, 0.3, 1 - uv.y)) * 0.92);
    const float2 v = (uv - 0.5) * float2(params.w / 1.78, 1);
    c *= 1 - 0.35 * smoothstep(0.35, 0.9, length(v));
    return float4(c, 1);
}
)";

struct BackgroundConstants {
    float a_rect[4], b_rect[4], params[4];
};

// --- the launcher ---

struct Trail {
    float x, y, speed, length, depth;  // depth: 0.25 far .. 1 near
    ImU32 colour;
};

// A background picture: the disc's artwork (512x256 inside a painted frame), or one of the player's own.
struct BackgroundPicture {
    ComPtr<ID3D11ShaderResourceView> view;
    float aspect = 2;
    bool framed = true;
};

// The player's own picture, decoded on the loader thread.
struct OwnPicture {
    std::vector<uint8_t> bgra;
    UINT width = 0, height = 0;
};

// Launcher-only preview: XAudio2 supports looping and per-voice volume, unlike PlaySoundW.
// Only uncompressed 16-bit PCM WAVs are accepted, matching the loading music runtime.
class LoadingMusicPreview {
public:
    ~LoadingMusicPreview() { stop(); }
    int track() const { return track_; }
    void stop() {
        if (voice_) { voice_->Stop(); voice_->DestroyVoice(); voice_ = nullptr; }
        if (master_) { master_->DestroyVoice(); master_ = nullptr; }
        engine_.Reset();
        samples_.clear();
        track_ = 0;
        started_at_ms_ = 0;
    }
    bool start(int track, const std::filesystem::path& path) {
        stop();
        std::ifstream in(path, std::ios::binary);
        char riff[12]{};
        if (!in.read(riff, 12) || std::memcmp(riff, "RIFF", 4) || std::memcmp(riff + 8, "WAVE", 4)) return false;
        auto read32 = [](const char* p) -> uint32_t {
            return uint32_t(uint8_t(p[0])) | (uint32_t(uint8_t(p[1])) << 8) |
                   (uint32_t(uint8_t(p[2])) << 16) | (uint32_t(uint8_t(p[3])) << 24);
        };
        auto read16 = [](const char* p) -> uint16_t { return uint16_t(uint8_t(p[0])) | uint16_t(uint8_t(p[1]) << 8); };
        WAVEFORMATEX fmt{};
        bool have_fmt = false, have_data = false;
        for (int i = 0; i < 128 && in && !(have_fmt && have_data); ++i) {
            char header[8]{};
            if (!in.read(header, 8)) break;
            const uint32_t len = read32(header + 4);
            if (len > 32 * 1024 * 1024) return false;
            const auto next = in.tellg() + std::streamoff(len + (len & 1));
            if (!std::memcmp(header, "fmt ", 4) && len >= 16 && len <= 64) {
                char data[64]{};
                if (!in.read(data, len)) return false;
                fmt.wFormatTag = read16(data);
                fmt.nChannels = read16(data + 2);
                fmt.nSamplesPerSec = read32(data + 4);
                fmt.nAvgBytesPerSec = read32(data + 8);
                fmt.nBlockAlign = read16(data + 12);
                fmt.wBitsPerSample = read16(data + 14);
                have_fmt = true;
            } else if (!std::memcmp(header, "data", 4) && len && !(len & 1)) {
                samples_.resize(len);
                if (!in.read(reinterpret_cast<char*>(samples_.data()), len)) { stop(); return false; }
                have_data = true;
            }
            in.clear();
            in.seekg(next);
        }
        if (!have_fmt || !have_data || fmt.wFormatTag != WAVE_FORMAT_PCM ||
            (fmt.nChannels != 1 && fmt.nChannels != 2) || fmt.wBitsPerSample != 16 ||
            fmt.nSamplesPerSec < 8000 || fmt.nSamplesPerSec > 192000 ||
            fmt.nBlockAlign != fmt.nChannels * 2 || samples_.size() % fmt.nBlockAlign) { stop(); return false; }
        if (FAILED(XAudio2Create(engine_.GetAddressOf(), 0, XAUDIO2_DEFAULT_PROCESSOR)) ||
            FAILED(engine_->CreateMasteringVoice(&master_)) ||
            FAILED(engine_->CreateSourceVoice(&voice_, &fmt))) { stop(); return false; }
        XAUDIO2_BUFFER buffer{};
        buffer.AudioBytes = static_cast<UINT32>(samples_.size());
        buffer.pAudioData = samples_.data();
        buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
        // Start silent: the launcher updates volume every frame with a short fade-in.
        if (FAILED(voice_->SetVolume(0.0f)) ||
            FAILED(voice_->SubmitSourceBuffer(&buffer)) || FAILED(voice_->Start())) { stop(); return false; }
        started_at_ms_ = GetTickCount64();
        track_ = track;
        return true;
    }
    void volume(float master, float music) {
        if (voice_) {
            // Ramp in over 80 ms to avoid a click from a sudden silence-to-waveform jump.
            const float elapsed = static_cast<float>(GetTickCount64() - started_at_ms_);
            const float fade = std::clamp(elapsed / 80.0f, 0.0f, 1.0f);
            voice_->SetVolume(std::clamp(master, 0.0f, 100.0f) *
                              std::clamp(music, 0.0f, 100.0f) / 10000.0f * fade);
        }
    }
private:
    Microsoft::WRL::ComPtr<IXAudio2> engine_;
    IXAudio2MasteringVoice* master_ = nullptr;
    IXAudio2SourceVoice* voice_ = nullptr;
    std::vector<uint8_t> samples_;
    int track_ = 0;
    ULONGLONG started_at_ms_ = 0;
};

// What the launcher fits the settings to: the monitor its window is on and the graphics card the game draws with (the
// high-performance one, as renderer_d3d11.cpp picks it).
struct SystemInfo {
    int width = 0, height = 0, hz = 0;
    std::string gpu;
    uint64_t video_memory = 0;  // the card's own memory; an integrated chip has little or none
    bool dedicated = false;
};

class Launcher {
public:
    Launcher(HWND window, const std::filesystem::path& exe_directory, bool in_game = false)
        : window_(window), exe_directory_(exe_directory), in_game_(in_game) {}
    std::optional<GameDisc> run();

    // In game: the same pages over the paused game, drawn by the renderer (overlay, on the GPU thread) into its back
    // buffer. Opening pauses the game; closing resumes it once the keys and buttons used are let go.
    void overlay(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11RenderTargetView* target, UINT width,
                 UINT height);
    void request_open() { open_requested_ = true; }
    void request_toggle() { toggle_requested_ = true; }
    bool visible() const { return visible_; }
    void set_disc_path(const std::filesystem::path& path) { disc_path_ = path; }

private:
    // In game, kPlay is the pause page. kLauncher and kQuit have no page: they ask for confirmation.
    enum class Page { kPlay, kSettings, kControls, kMusic, kCheats, kAbout, kLauncher, kQuit };
    enum class Confirm { kNone, kLauncher, kQuit, kKeys, kCrash };
    Confirm confirm_ = Confirm::kNone;  // what is asked first
    bool confirm_yes_ = false;          // the button selected; Cancel until moved
    float confirm_since_ = 0;
    int confirm_frame_ = 0;
    bool confirming() const { return confirm_ != Confirm::kNone; }
    void ask(Confirm what) {
        confirm_ = what;
        confirm_yes_ = false;
        confirm_since_ = static_cast<float>(ImGui::GetTime());
        confirm_frame_ = ImGui::GetFrameCount();
    }
    void confirm_dialog();

    bool start_graphics();
    void start_imgui();
    void stop_graphics();
    void load_fonts();
    void frame_in_game(float now);
    void header(float since);
    void panel(float now, float since);
    void after_frame(float now, float since);
    void back_to_menu();
    void leave_page_on_left();
    // The page's first widget takes the keyboard and controller focus after Right or Enter in the menu.
    void claim_focus() {
        if (!focus_panel_) return;
        ImGui::SetKeyboardFocusHere();
        ImGui::SetNavCursorVisible(true);  // without it A does nothing until a direction is pressed
        focus_panel_ = false;
    }
    // Keyboard and controller: the menu on the left (handled by side_menu) or the page (ImGui's navigation).
    void configure_navigation() {
        constexpr ImGuiConfigFlags kNavigation = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
        ImGuiIO& io = ImGui::GetIO();
        if (confirming() || (menu_has_focus_ && !wizard_)) {
            io.ConfigFlags &= ~kNavigation;
        } else {
            io.ConfigFlags |= kNavigation;
        }
    }
    void draw_frame_counter(float now);
    void draw_menu_hint(float now);
    void side_menu(float now, float since, const char* const* labels, const Page* targets, int count);
    void bottom_bar(float since);
    void resume();
    void stop_rumble();
    void poll_gamepads(float now);  // every controller slot into ImGui's keys, the left stick as a d-pad
    void focus_ring();              // the launcher's focus look on a standard ImGui widget
    // The selection of keys and controller: one lit row with a leaning mark, drawn under the page's widgets.
    bool nav_selected() const;
    void focus_frame(ImVec2 a, ImVec2 b, bool hover = false);  // hover: the row lights up under the mouse too
    int value_step();  // left or right on the selected row: -1 or 1; 0 for nothing
    bool step_slider(float* value, float minimum, float maximum);  // the same on a slider, by a twentieth
    bool row_marked_ = false, status_keeps_focus_ = false;
    ImVec2 row_a_{}, row_b_{}, hover_a_{}, hover_b_{};
    bool row_hovered_ = false, mark_shown_ = false;
    ImVec4 mark_{};  // the lit row as drawn, sliding to row_a_ and row_b_; from the page's top
    int value_moved_frame_ = -1;  // left changed a value in this frame: it does not leave the page
    float pad_icon(ImDrawList* list, const char* name, ImVec2 at, float h, bool draw = true);
    void resize_if_needed();
    void upload_art();
    void start_art_loader(const std::filesystem::path& disc_path);
    void draw_background(float now);
    void frame(float now, float dt);

    // Layout helpers: design pixels (1600x900) times scale_.
    float px(float value) const { return value * scale_; }
    void text(ImFont* font, float size, ImVec2 at, ImU32 colour, const char* str, float wrap = 0);
    ImVec2 measure(ImFont* font, float size, const char* str, float wrap = 0) const;
    void skewed_rect(ImDrawList* list, ImVec2 a, ImVec2 b, ImU32 left, ImU32 right, float skew_ratio = 0.21f);
    float anim(ImGuiID id, bool on, float speed = 12.0f);
    float glide(ImGuiID id, float target);  // a position that slides to its new place, and starts there
    void section(const char* label);        // a small heading over a group of rows

    // Panel content: cursor_ moves down.
    void title(const char* str);
    void lead(const char* str);
    // `second_label`: one more button on the row, to the left of the first; `second_pressed` tells when it is pressed.
    bool status(bool good, const char* heading, const char* detail, const char* button_label, const char* id,
                bool pulse = false, const char* second_label = nullptr, const char* second_id = nullptr,
                bool* second_pressed = nullptr);
    bool small_button(const char* label, ImVec2 at, const char* id, ImVec2* size_out = nullptr);
    bool big_button(const char* label, const char* id, bool pulse);
    bool tabs(const char* const* labels, int count, int* current);
    // `restart`: a key the game reads once; in game, the detail says it applies at the next start.
    // `control`: the width (unscaled px) of the control on the row's right, which the detail wraps before.
    void row(const char* heading, const char* detail, bool restart = false, float control = 270);
    // `details`: a second line under each label; `wide`: the control's width (unscaled px), 270 by default.
    bool segmented(const char* id, const char* const* labels, int count, int* current, const char* const* details = nullptr,
                   float wide = 0);
    bool slider(const char* id, float* value, float minimum, float maximum, const char* format);
    // A drop-down list on the row's right (270 px), after row().
    bool combo(const char* id, const char* const* items, int count, int* current);
    bool compact_slider(const char* label, const char* id, float* value, float minimum, float maximum, ImVec2 at,
                        float width);
    // ImGui::SliderFloat with its text hidden and the value drawn beside the grab, on the side with more room, so the
    // grab never covers it.
    bool value_slider(const char* id, float* value, float minimum, float maximum, const char* format, float font_size);
    void steps(int current, int total);

    void page_play();
    void page_settings();
    void page_controls();
    void page_cheats();
    bool button_row(const char* heading, const char* detail, const char* label, const char* id);
    std::string apply_auto();
    void page_about();
    void update_row(bool always);
    void page_update();
    bool self_update();
    void start_update_download();
    void install_update();
    bool install_requested_ = false;  // Install pressed: started between frames (install_update)
    bool update_prompt_ = false, update_prompt_shown_ = false;  // the new version's notice, once per start
    Page update_prompt_page_ = Page::kPlay;                      // another page from the menu closes it
    void move_data_row();
    void page_move_data();
    bool update_available();
    bool installed_copy();
    void page_wizard();
    void page_paused();
    void page_music();
    void page_loading_music();
    void refresh_loading_music_cache();
    void upload_legal(const std::shared_ptr<const LegalPage>& page);
    void draw_legal_screen(const std::shared_ptr<const LegalPage>& page);
    // The file dialog makes the game window its owner, which needs the window thread: never while g_ui_mutex is
    // held (that thread waits for it in window_hook). Clicks only ask for it; run() opens it between frames.
    void choose_disc() { choose_disc_requested_ = true; }
    void run_disc_dialog();
    // Your music (page_music): the playlist open (-1 the list), the pages shown, the name being typed.
    enum class MusicDialog { kNone, kFolder, kNewPlaylist, kAddSongs, kLoadingFolder };  // opened between frames, like the disc's
    static constexpr int kNotRenaming = -2, kRenamingPlaylist = -1;      // else the song renamed
    MusicDialog music_dialog_ = MusicDialog::kNone;
    int music_section_ = 0, loading_section_ = 0;
    LoadingMusicPreview preview_;
    std::string loading_import_message_;
    bool loading_cache_valid_ = false;
    std::array<bool, 19> loading_installed_{};
    std::array<std::string, 19> loading_titles_{};
    int loading_track_count_ = 0;
    int loading_weight_page_ = 0;
    size_t music_dialog_index_ = 0;  // the playlist Add songs is for
    int music_open_ = -1, music_list_page_ = 0, music_song_page_ = 0, music_renaming_ = kNotRenaming;
    char music_name_[128] = {};
    bool music_name_focus_ = false;
    std::string music_confirm_;  // the Delete pressed once ("playlist", "song<n>"), until 4 s after
    double music_confirm_time_ = 0;
    int rows_fit(float row, float below) const;
    float button_width(const char* label) const;
    bool delete_button(const std::string& what, ImVec2 at, const char* id);
    std::optional<std::wstring> name_field(const char* id, ImVec2 at, float width);
    std::optional<std::wstring> take_name();
    void start_renaming(int what, const std::wstring& name);
    void music_pager(int& page, int pages);
    void music_list(const std::vector<MusicPlaylist>& playlists);
    MusicChange music_playlist(const MusicPlaylist& playlist, size_t index);
    void set_setting(const char* key, float value) { setting_save(key, value); }
    int style() const;
    void apply_style(int style);
    void style_table();
    void style_summary();

    HWND window_;
    std::filesystem::path exe_directory_;
    const bool in_game_;
    std::filesystem::path disc_path_;  // in game: for the logo
    std::atomic<bool> open_requested_{false}, toggle_requested_{false}, visible_{false};
    bool resuming_ = false;
    bool menu_has_focus_ = true, focus_panel_ = false, left_pending_ = false;
    int menu_cursor_ = 0;
    ImGuiID left_from_ = 0;
    float resume_since_ = 0, now_ = 0;
    LARGE_INTEGER clock_start_{};
    uint32_t counted_frames_ = 0;
    float counted_since_ = -1, frames_per_second_ = 0;
    decltype(&XInputSetState) xinput_set_state_ = nullptr;
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain1> swap_chain_;
    ComPtr<ID3D11RenderTargetView> target_;
    ComPtr<ID3D11VertexShader> background_vs_;
    ComPtr<ID3D11PixelShader> background_ps_;
    ComPtr<ID3D11Buffer> background_constants_;
    ComPtr<ID3D11SamplerState> sampler_;
    UINT width_ = 0, height_ = 0;
    float scale_ = 1;

    ImFont *body_ = nullptr, *body_bold_ = nullptr, *italic_ = nullptr, *heading_ = nullptr, *black_ = nullptr;
    std::shared_ptr<const LegalPage> legal_drawn_;  // whose textures these are
    std::vector<ComPtr<ID3D11ShaderResourceView>> legal_atlas_;
    ComPtr<ID3D11ShaderResourceView> legal_star_, legal_dolby_, legal_logo_;
    std::vector<std::pair<int, std::vector<char>>> font_data_;

    std::optional<GameDisc> disc_;
    std::string disc_problem_;
    std::mutex art_mutex_;
    std::optional<LauncherArt> loaded_art_;  // from the loader thread, uploaded by the next frame
    std::vector<OwnPicture> own_pictures_;   // the same
    std::thread art_thread_;
    ComPtr<ID3D11ShaderResourceView> logo_;
    std::vector<BackgroundPicture> artwork_;
    int slide_ = 0;
    float slide_start_ = -100;

    std::unique_ptr<LauncherMusic> music_;
    UpdateCheck updates_;
    std::thread update_thread_, download_thread_;
    std::thread dlss_thread_;  // upscale64 --check: whether DLSS runs here
    std::atomic<int> dlss_ready_{-1};  // -2 no helper beside the game (no rows), -1 still checking, 0 no, 1 yes
    decltype(&XInputGetState) xinput_get_state_ = nullptr;
    bool pad_connected_ = false;
    bool pad_present_[4] = {};
    float pad_rescan_ = -10;
    int stick_x_ = 0, stick_y_ = 0;  // the left stick as a d-pad direction, with hysteresis
    float stick_repeat_at_ = 0;      // when the held stick next counts as a press (kStickDelay, then kStickRate)
    bool opening_buttons_held_ = false;  // Back+Start opened the menu: ignored until let go, or Start would resume it

    Page page_ = Page::kPlay;
    float page_since_ = 0;
    int settings_tab_ = 0, controls_tab_ = 0, cheats_tab_ = 0, about_tab_ = 0, entered_page_frame_ = -1;
    struct TabMotion {
        int shown;
        float since, from;  // when it changed, and from which side the new content comes
    };
    std::unordered_map<const int*, TabMotion> tab_motion_;
    int hover_item_ = -1;                 // side menu: the item the mouse rests on, selected after a short dwell
    float hover_since_ = 0;
    bool hover_armed_ = false;
    int cancel_frame_ = -1;               // the frame a rebinding was cancelled on: B does nothing else then
    bool wizard_ = false;
    SystemInfo system_;
    std::string system_line_, auto_line_;  // what was found; what the Auto button set
    bool move_prompt_ = false;  // the page offering to move an earlier version's files, before all else
    int wizard_step_ = 0;
    int rebinding_ = -1;
    float rebinding_since_ = 0;
    bool done_ = false, play_ = false, choose_disc_requested_ = false;
    float start_time_ = 0;

    ImDrawList* list_ = nullptr;
    ImVec2 origin_;  // panel content top left
    float panel_width_ = 0, cursor_ = 0, row_extra_ = 0;
    // The page's column runs from the top to the bottom bar; a longer page scrolls in it (the wheel, or the selection
    // kept in sight). view_top_/view_bottom_: the part of the screen the page shows.
    float scroll_ = 0, scroll_target_ = 0, view_top_ = 0, view_bottom_ = 0;
    Page scroll_page_ = Page::kPlay;
    int scroll_tab_ = 0;
    ImGuiID scrolled_to_ = 0;  // the selection last brought into sight
    // The page's items come in one after another: each title, row and button counts one (enter_item).
    void enter_item();
    int item_count_ = 0;
    float item_shift_ = 0, page_alpha_ = 1;
    std::unordered_map<ImGuiID, float> anims_;
    std::vector<Trail> trails_;
    float beat_ = 0;  // the music's loudness, smoothed: the trails follow it
    std::vector<ImVec4> drops_;
};

std::vector<char> load_font_resource(int id) {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&load_font_resource), &module);
    HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
    HGLOBAL handle = resource ? LoadResource(module, resource) : nullptr;
    const char* data = handle ? static_cast<const char*>(LockResource(handle)) : nullptr;
    return data ? std::vector<char>(data, data + SizeofResource(module, resource)) : std::vector<char>();
}

bool Launcher::start_graphics() {
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, 2,
                                 D3D11_SDK_VERSION, &device_, nullptr, &context_))) {
        return false;
    }
    ComPtr<IDXGIDevice> dxgi_device;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> factory;
    device_.As(&dxgi_device);
    if (!dxgi_device || FAILED(dxgi_device->GetAdapter(&adapter)) || FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) {
        return false;
    }
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    if (FAILED(factory->CreateSwapChainForHwnd(device_.Get(), window_, &desc, nullptr, nullptr, &swap_chain_))) return false;
    factory->MakeWindowAssociation(window_, DXGI_MWA_NO_ALT_ENTER);

    ComPtr<ID3DBlob> vs, ps, errors;
    if (FAILED(D3DCompile(kBackgroundShader, sizeof(kBackgroundShader) - 1, "launcher background", nullptr, nullptr, "vs",
                          "vs_5_0", 0, 0, &vs, &errors)) ||
        FAILED(D3DCompile(kBackgroundShader, sizeof(kBackgroundShader) - 1, "launcher background", nullptr, nullptr, "ps",
                          "ps_5_0", 0, 0, &ps, &errors))) {
        log_line("launcher: background shader: %s", errors ? static_cast<const char*>(errors->GetBufferPointer()) : "?");
        return false;
    }
    device_->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &background_vs_);
    device_->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &background_ps_);
    D3D11_BUFFER_DESC constants{};
    constants.ByteWidth = sizeof(BackgroundConstants);
    constants.Usage = D3D11_USAGE_DEFAULT;
    constants.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    device_->CreateBuffer(&constants, nullptr, &background_constants_);
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    device_->CreateSamplerState(&sampler, &sampler_);
    start_imgui();
    return true;
}

// ImGui on device_ and context_, with the launcher's fonts and colours, and SDL for the controller status.
void Launcher::start_imgui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    ImGui_ImplWin32_Init(window_);
    ImGui_ImplDX11_Init(device_.Get(), context_.Get());
    load_fonts();

    ImGuiStyle& style = ImGui::GetStyle();
    style.FrameRounding = 0;
    style.FrameBorderSize = 0;
    style.PopupRounding = 0;
    style.GrabMinSize = 14;
    style.GrabRounding = 0;
    ImVec4* colours = style.Colors;
    colours[ImGuiCol_Text] = ImGui::ColorConvertU32ToFloat4(kInk);
    colours[ImGuiCol_FrameBg] = ImVec4(1, 1, 1, 0.07f);
    colours[ImGuiCol_FrameBgHovered] = ImVec4(1, 1, 1, 0.12f);
    colours[ImGuiCol_FrameBgActive] = ImVec4(1, 1, 1, 0.16f);
    colours[ImGuiCol_SliderGrab] = ImGui::ColorConvertU32ToFloat4(kRed);
    colours[ImGuiCol_SliderGrabActive] = ImVec4(1, 0.35f, 0.38f, 1);
    colours[ImGuiCol_PopupBg] = ImVec4(0.07f, 0.07f, 0.08f, 0.97f);
    colours[ImGuiCol_Header] = ImGui::ColorConvertU32ToFloat4(kRed);
    colours[ImGuiCol_HeaderHovered] = ImVec4(0.89f, 0.15f, 0.18f, 0.7f);
    colours[ImGuiCol_HeaderActive] = ImGui::ColorConvertU32ToFloat4(kRedDark);
    colours[ImGuiCol_Button] = ImVec4(1, 1, 1, 0.07f);
    colours[ImGuiCol_ButtonHovered] = ImVec4(0.89f, 0.15f, 0.18f, 0.6f);
    colours[ImGuiCol_NavCursor] = ImVec4(0, 0, 0, 0);  // the widgets draw their own focus (anim, focus_ring)
    colours[ImGuiCol_Border] = ImVec4(1, 1, 1, 0.1f);

    if (gamepad_init()) {
        xinput_get_state_ = gamepad_get_state;
        xinput_set_state_ = gamepad_set_state;
    }
}

void Launcher::load_fonts() {
    ImGuiIO& io = ImGui::GetIO();
    const auto add = [&](int id, bool symbols) -> ImFont* {
        font_data_.emplace_back(id, load_font_resource(id));
        std::vector<char>& data = font_data_.back().second;
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false;
        ImFont* font = data.empty() ? io.Fonts->AddFontDefault()
                                    : io.Fonts->AddFontFromMemoryTTF(data.data(), static_cast<int>(data.size()), 20.0f, &config);
        if (symbols) {  // arrows and other signs Barlow lacks
            ImFontConfig merge;
            merge.MergeMode = true;
            io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisym.ttf", 20.0f, &merge);
        }
        return font;
    };
    body_ = add(IDR_FONT_MEDIUM, true);
    body_bold_ = add(IDR_FONT_SEMIBOLD, true);
    italic_ = add(IDR_FONT_MEDIUM_ITALIC, false);
    heading_ = add(IDR_FONT_EXTRABOLD_ITALIC, false);
    black_ = add(IDR_FONT_BLACK_ITALIC, false);
    io.FontDefault = body_;
}

void Launcher::stop_graphics() {
    music_.reset();  // fades out
    if (art_thread_.joinable()) art_thread_.join();
    if (update_thread_.joinable()) update_thread_.join();
    updates_.cancel = true;
    if (download_thread_.joinable()) download_thread_.join();
    if (dlss_thread_.joinable()) dlss_thread_.join();
    {
        std::lock_guard<std::recursive_mutex> lock(g_ui_mutex);
        nv2a_set_window_hook(nullptr);
    }
    if (ImGui::GetCurrentContext()) {  // none when Direct3D 11 failed before start_imgui
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }
    logo_.Reset();
    legal_atlas_.clear();
    legal_star_.Reset(), legal_dolby_.Reset(), legal_logo_.Reset();
    artwork_.clear();
    target_.Reset();
    if (context_) {
        context_->ClearState();
        context_->Flush();
    }
    swap_chain_.Reset();
    background_vs_.Reset();
    background_ps_.Reset();
    background_constants_.Reset();
    sampler_.Reset();
    context_.Reset();
    device_.Reset();
}

void Launcher::resize_if_needed() {
    RECT client{};
    GetClientRect(window_, &client);
    const UINT width = std::max<LONG>(1, client.right), height = std::max<LONG>(1, client.bottom);
    if (target_ && width == width_ && height == height_) return;
    target_.Reset();
    swap_chain_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    ComPtr<ID3D11Texture2D> buffer;
    swap_chain_->GetBuffer(0, IID_PPV_ARGS(&buffer));
    device_->CreateRenderTargetView(buffer.Get(), nullptr, &target_);
    width_ = width;
    height_ = height;
    scale_ = launcher_scale(static_cast<float>(width), static_cast<float>(height));
}

ComPtr<ID3D11ShaderResourceView> dxt_texture(ID3D11Device* device, const DxtImage& image) {
    if (image.blocks.empty()) return nullptr;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = image.width;
    desc.Height = image.height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_BC3_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA data{image.blocks.data(), image.width / 4 * 16, 0};
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    if (SUCCEEDED(device->CreateTexture2D(&desc, &data, &texture))) device->CreateShaderResourceView(texture.Get(), nullptr, &view);
    return view;
}

// The player's own version of the game's logo, the same file the game draws in its menus (textures_replace, by the
// texture's hash). Shown a level down from a large picture: ImGui's sampler reads one level only, and would alias it.
// A picture with all its levels; `level_down` shows it from the second level only.
ComPtr<ID3D11ShaderResourceView> picture_texture(ID3D11Device* device, ID3D11DeviceContext* context,
                                                 const std::vector<uint8_t>& bgra, UINT width, UINT height, bool level_down) {
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> all_levels, view;
    if (FAILED(device->CreateTexture2D(&desc, nullptr, &texture)) ||
        FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &all_levels))) {
        return nullptr;
    }
    context->UpdateSubresource(texture.Get(), 0, nullptr, bgra.data(), width * 4, 0);
    context->GenerateMips(all_levels.Get());
    if (!level_down) return all_levels;
    D3D11_SHADER_RESOURCE_VIEW_DESC level{};
    level.Format = desc.Format;
    level.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    level.Texture2D.MostDetailedMip = 1;
    level.Texture2D.MipLevels = 1;
    if (FAILED(device->CreateShaderResourceView(texture.Get(), &level, &view))) return nullptr;
    return view;
}

// With `ports`, mc3port's own where the player has none: as the renderer does for the game's screens.
ComPtr<ID3D11ShaderResourceView> replaced_logo(ID3D11Device* device, ID3D11DeviceContext* context, bool ports) {
    // The player's own first, then the one mc3port ships (textures_port).
    std::error_code error;
    std::filesystem::path file = data_directory() / "textures_replace" / "4B08E442017FBC3F.png";
    if (!std::filesystem::exists(file, error) && ports) file = program_directory() / "textures_port" / "4B08E442017FBC3F.png";
    std::vector<uint8_t> bgra;
    UINT width = 0, height = 0;
    if (!std::filesystem::exists(file, error) || !renderer_load_picture(file, bgra, width, height)) return nullptr;
    ComPtr<ID3D11ShaderResourceView> view = picture_texture(device, context, bgra, width, height, width >= 1024 && height >= 2);
    if (view) log_line("launcher: logo from %s", file.filename().string().c_str());
    return view;
}

// The player's own backgrounds: every picture Windows can read in launcher_backgrounds, in the data folder; without
// any, mc3port's own (backgrounds_port, beside mc3.exe). Shown instead of the disc's artwork, in a random order.
std::vector<OwnPicture> load_backgrounds_from(const std::filesystem::path& folder) {
    constexpr size_t kMost = 30;  // shortcut: all decoded in memory at once, fine for a few dozen screen-sized pictures
    std::vector<OwnPicture> found;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end;
         !error && it != end && found.size() < kMost; it.increment(error)) {
        OwnPicture picture;
        if (it->is_regular_file(error) && renderer_load_picture(it->path(), picture.bgra, picture.width, picture.height) &&
            picture.width && picture.height) {
            found.push_back(std::move(picture));
        }
    }
    std::shuffle(found.begin(), found.end(), std::mt19937(std::random_device{}()));
    if (!found.empty()) log_line("launcher: %zu backgrounds from %s", found.size(), folder.filename().string().c_str());
    return found;
}

std::vector<OwnPicture> load_own_backgrounds() {
    std::vector<OwnPicture> own = load_backgrounds_from(data_directory() / "launcher_backgrounds");
    return own.empty() ? load_backgrounds_from(program_directory() / "backgrounds_port") : own;
}

void Launcher::start_art_loader(const std::filesystem::path& disc_path) {
    if (art_thread_.joinable()) art_thread_.join();
    art_thread_ = std::thread([this, disc_path] {
        std::string error;
        const std::unique_ptr<XdvdfsImage> disc = XdvdfsImage::open(disc_path, &error);
        if (!disc) return;
        LauncherArt art = load_launcher_art(*disc);
        std::vector<OwnPicture> own = load_own_backgrounds();
        std::lock_guard<std::mutex> lock(art_mutex_);
        loaded_art_ = std::move(art);
        own_pictures_ = std::move(own);
    });
}

void Launcher::upload_art() {
    std::optional<LauncherArt> art;
    std::vector<OwnPicture> own;
    {
        std::lock_guard<std::mutex> lock(art_mutex_);
        art.swap(loaded_art_);
        own.swap(own_pictures_);
    }
    if (!art) return;
    logo_ = replaced_logo(device_.Get(), context_.Get(), true);
    if (!logo_) logo_ = dxt_texture(device_.Get(), art->logo);
    artwork_.clear();
    if (in_game_) return;  // the game is the background
    for (const OwnPicture& picture : own) {
        if (ComPtr<ID3D11ShaderResourceView> view =
                picture_texture(device_.Get(), context_.Get(), picture.bgra, picture.width, picture.height, false)) {
            artwork_.push_back({view, static_cast<float>(picture.width) / static_cast<float>(picture.height), false});
        }
    }
    for (const DxtImage& picture : art->artwork) {
        if (!artwork_.empty() && !artwork_.front().framed) break;  // the player's own instead
        if (ComPtr<ID3D11ShaderResourceView> view = dxt_texture(device_.Get(), picture)) artwork_.push_back({view});
    }
    slide_ = 0;
    slide_start_ = -100;
}

// The part of a picture covering the screen, zoomed by `zoom`, panned by `pan`; the disc's inside its painted frame.
void cover_rect(float screen_aspect, float zoom, float pan, const BackgroundPicture& picture, float* rect) {
    const float kWidth = picture.aspect, kHeight = 1, margin = picture.framed ? 0.03f : 0;
    const float kInnerWidth = kWidth * (1 - 2 * margin), kInnerHeight = kHeight * (picture.framed ? 0.88f : 1);
    float w, h;
    if (screen_aspect < kInnerWidth / kInnerHeight) {
        h = kInnerHeight / zoom;
        w = h * screen_aspect;
    } else {
        w = kInnerWidth / zoom;
        h = w / screen_aspect;
    }
    const float cx = std::clamp(kWidth * (0.5f - pan), kWidth * margin + w / 2, kWidth * (1 - margin) - w / 2);
    const float cy = kHeight * (picture.framed ? 0.47f : 0.5f);
    rect[0] = (cx - w / 2) / kWidth;
    rect[1] = (cy - h / 2) / kHeight;
    rect[2] = w / kWidth;
    rect[3] = h / kHeight;
}

void Launcher::draw_background(float now) {
    constexpr float kSlide = 7.0f, kFade = 1.6f, kZoomTime = 9.0f;
    if (!artwork_.empty() && now - slide_start_ >= kSlide) {
        slide_ = slide_start_ < 0 ? 0 : (slide_ + 1) % static_cast<int>(artwork_.size());
        slide_start_ = now;
    }
    BackgroundConstants constants{};
    const float aspect = static_cast<float>(width_) / static_cast<float>(height_);
    ID3D11ShaderResourceView* views[2] = {};
    if (!artwork_.empty()) {
        const int previous = (slide_ + static_cast<int>(artwork_.size()) - 1) % static_cast<int>(artwork_.size());
        const float age = now - slide_start_;
        const float previous_age = age + kSlide;
        const float fade_in = artwork_.size() > 1 ? std::clamp(age / kFade, 0.0f, 1.0f) : 1.0f;
        cover_rect(aspect, 1.08f + 0.10f * std::min(previous_age / kZoomTime, 1.0f),
                   0.02f * std::min(previous_age / kZoomTime, 1.0f), artwork_[previous], constants.a_rect);
        cover_rect(aspect, 1.08f + 0.10f * std::min(age / kZoomTime, 1.0f), 0.02f * std::min(age / kZoomTime, 1.0f),
                   artwork_[slide_], constants.b_rect);
        constants.params[0] = fade_in;
        constants.params[1] = artwork_[slide_].framed ? 1.0f : 2.0f;
        views[0] = artwork_[previous].view.Get();
        views[1] = artwork_[slide_].view.Get();
    }
    constants.params[2] = now;
    constants.params[3] = aspect;
    context_->UpdateSubresource(background_constants_.Get(), 0, nullptr, &constants, 0, 0);
    ID3D11RenderTargetView* target = target_.Get();
    context_->OMSetRenderTargets(1, &target, nullptr);
    const D3D11_VIEWPORT viewport{0, 0, static_cast<float>(width_), static_cast<float>(height_), 0, 1};
    context_->RSSetViewports(1, &viewport);
    context_->IASetInputLayout(nullptr);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(background_vs_.Get(), nullptr, 0);
    context_->PSSetShader(background_ps_.Get(), nullptr, 0);
    ID3D11Buffer* buffer = background_constants_.Get();
    context_->PSSetConstantBuffers(0, 1, &buffer);
    context_->PSSetShaderResources(0, 2, views);
    ID3D11SamplerState* sampler = sampler_.Get();
    context_->PSSetSamplers(0, 1, &sampler);
    context_->Draw(3, 0);
}

// --- drawing helpers ---

void Launcher::text(ImFont* font, float size, ImVec2 at, ImU32 colour, const char* str, float wrap) {
    list_->AddText(font, size, at, fade(colour), str, nullptr, wrap);
}

ImVec2 Launcher::measure(ImFont* font, float size, const char* str, float wrap) const {
    return font->CalcTextSizeA(size, FLT_MAX, wrap, str);
}

// A parallelogram leaning right like the game's italic menus, coloured left to right.
void Launcher::skewed_rect(ImDrawList* list, ImVec2 a, ImVec2 b, ImU32 left, ImU32 right, float skew_ratio) {
    const float skew = (b.y - a.y) * skew_ratio;
    const ImVec2 uv = ImGui::GetDrawListSharedData()->TexUvWhitePixel;
    list->PrimReserve(6, 4);
    const ImDrawIdx index = static_cast<ImDrawIdx>(list->_VtxCurrentIdx);
    list->PrimWriteIdx(index);
    list->PrimWriteIdx(static_cast<ImDrawIdx>(index + 1));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(index + 2));
    list->PrimWriteIdx(index);
    list->PrimWriteIdx(static_cast<ImDrawIdx>(index + 2));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(index + 3));
    list->PrimWriteVtx(ImVec2(a.x + skew, a.y), uv, fade(left));
    list->PrimWriteVtx(ImVec2(b.x + skew, a.y), uv, fade(right));
    list->PrimWriteVtx(ImVec2(b.x, b.y), uv, fade(right));
    list->PrimWriteVtx(ImVec2(a.x, b.y), uv, fade(left));
}

float Launcher::anim(ImGuiID id, bool on, float speed) {
    float& value = anims_[id];
    value += ((on ? 1.0f : 0.0f) - value) * std::min(1.0f, ImGui::GetIO().DeltaTime * speed);
    return value;
}

float Launcher::glide(ImGuiID id, float target) {
    float& value = anims_.try_emplace(id, target).first->second;
    value += (target - value) * std::min(1.0f, ImGui::GetIO().DeltaTime * 18);
    return value;
}

void Launcher::section(const char* label) {
    enter_item();
    cursor_ += px(8);
    text(heading_, px(17), ImVec2(origin_.x, origin_.y + cursor_), IM_COL32(255, 90, 90, 255), label);
    cursor_ += px(28);
}

void Launcher::title(const char* str) {
    enter_item();
    text(black_, px(48), ImVec2(origin_.x, origin_.y + cursor_), kInk, str);
    cursor_ += px(56);
}

void Launcher::lead(const char* str) {
    enter_item();
    const ImVec2 size = measure(body_, px(21), str, panel_width_);
    text(body_, px(21), ImVec2(origin_.x, origin_.y + cursor_), kDim, str, panel_width_);
    cursor_ += size.y + px(20);
}

bool Launcher::small_button(const char* label, ImVec2 at, const char* id, ImVec2* size_out) {
    const ImVec2 size = measure(body_bold_, px(18), label);
    const ImVec2 box(size.x + px(28), size.y + px(12));
    ImGui::SetCursorScreenPos(at);
    claim_focus();
    const bool pressed = ImGui::InvisibleButton(id, box, kNavigable);
    const float hot = anim(ImGui::GetItemID(), ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride) || nav_selected());
    if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    const bool selected = nav_selected();
    list_->AddRectFilled(at, ImVec2(at.x + box.x, at.y + box.y), selected ? fade(kRed) : fade(kRed, hot * 0.25f));
    list_->AddRect(at, ImVec2(at.x + box.x, at.y + box.y), fade(mix(IM_COL32(255, 255, 255, 60), kRed, hot)), 0, 0, px(1.5f));
    focus_frame(ImVec2(origin_.x - px(24), at.y - px(7)), ImVec2(origin_.x + panel_width_ + px(14), at.y + box.y + px(7)));
    text(body_bold_, px(18), ImVec2(at.x + px(14), at.y + px(6)),
         selected ? IM_COL32_WHITE : mix(kInk, IM_COL32(255, 120, 125, 255), hot), label);
    if (size_out) *size_out = box;
    return pressed;
}

bool Launcher::status(bool good, const char* heading, const char* detail, const char* button_label, const char* id,
                      bool pulse, const char* second_label, const char* second_id, bool* second_pressed) {
    enter_item();
    const float height = px(64);
    const ImVec2 a(origin_.x, origin_.y + cursor_), b(origin_.x + panel_width_, a.y + height);
    const ImU32 accent = good ? kGreen : kAmber;
    list_->AddRectFilled(a, b, fade(pulse ? IM_COL32(255, 178, 30, 22) : IM_COL32(255, 255, 255, 10)));
    const ImVec2 dot(a.x + px(26), a.y + height / 2);
    list_->AddCircleFilled(dot, px(6), fade(accent));
    list_->AddCircleFilled(dot, px(12), fade(accent, 0.18f));
    if (pulse) {
        const float p = std::fmod(static_cast<float>(ImGui::GetTime()), 1.8f) / 1.8f;
        list_->AddCircle(dot, px(12) + px(14) * p, fade(accent, 0.6f * (1 - p)), 0, px(2));
    }
    const float button_x = button_label ? b.x - measure(body_bold_, px(18), button_label).x - px(28) - px(14) : b.x;
    const float second_x = second_label ? button_x - measure(body_bold_, px(18), second_label).x - px(28) - px(10) : button_x;
    list_->PushClipRect(a, ImVec2(second_x - px(12), b.y), true);  // texts stop before the buttons
    text(body_bold_, px(21), ImVec2(a.x + px(46), a.y + px(9)), kInk, heading);
    text(body_, px(17), ImVec2(a.x + px(46), a.y + px(35)), kDim, detail);
    list_->PopClipRect();
    const bool keep_focus_request = focus_panel_ && status_keeps_focus_;
    if (keep_focus_request) focus_panel_ = false;
    if (second_label && small_button(second_label, ImVec2(second_x, a.y + px(14)), second_id) && second_pressed) {
        *second_pressed = true;
    }
    const bool pressed = button_label && small_button(button_label, ImVec2(button_x, a.y + px(14)), id);
    if (button_label) focus_frame(a, b);  // on the row's own box: wider, it stood out of it on both sides
    if (keep_focus_request) focus_panel_ = true;
    cursor_ += height + px(10);
    return pressed;
}

bool Launcher::big_button(const char* label, const char* id, bool pulse) {
    enter_item();
    const ImVec2 size = measure(black_, px(40), label);
    const ImVec2 a(origin_.x, origin_.y + cursor_ + px(10)), b(a.x + size.x + px(110), a.y + px(64));
    ImGui::SetCursorScreenPos(a);
    claim_focus();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(b.x - a.x + px(14), b.y - a.y), kNavigable);
    const float hot = anim(ImGui::GetItemID(), ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride) || nav_selected());
    if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    focus_frame(ImVec2(origin_.x - px(24), a.y - px(8)), ImVec2(origin_.x + panel_width_ + px(14), b.y + px(8)));
    if (pulse) {
        const float p = std::fmod(static_cast<float>(ImGui::GetTime()), 2.2f) / 2.2f / 0.7f;
        if (p < 1) {
            const float grow = px(18) * p;
            skewed_rect(list_, ImVec2(a.x - grow, a.y - grow), ImVec2(b.x + grow, b.y + grow), fade(kRed, 0.45f * (1 - p)),
                        fade(kRed, 0.45f * (1 - p)));
        }
    }
    skewed_rect(list_, a, b, mix(kRed, IM_COL32(255, 80, 88, 255), hot * 0.6f), mix(kRedDark, kRed, hot * 0.5f));
    if (pulse) {  // ready: a light runs round the button's edge, a lap every 2.4 s
        const float skew = (b.y - a.y) * 0.21f;
        const ImVec2 corners[] = {ImVec2(a.x + skew, a.y), ImVec2(b.x + skew, a.y), b, ImVec2(a.x, b.y)};  // skewed_rect's
        float lengths[4], perimeter = 0;
        for (int i = 0; i < 4; ++i) {
            const float dx = corners[(i + 1) % 4].x - corners[i].x, dy = corners[(i + 1) % 4].y - corners[i].y;
            perimeter += lengths[i] = std::sqrt(dx * dx + dy * dy);
        }
        const float head = std::fmod(static_cast<float>(ImGui::GetTime()) / 2.4f, 1.0f) * perimeter, tail = px(160);
        constexpr int kSteps = 24;
        for (int s = 0; s < kSteps; ++s) {  // the tail fades out behind the head
            float d0 = head - tail * static_cast<float>(s) / kSteps, d1 = head - tail * static_cast<float>(s + 1) / kSteps;
            const auto point = [&](float d) {
                d = std::fmod(d + perimeter, perimeter);
                int i = 0;
                while (i < 3 && d > lengths[i]) d -= lengths[i++];
                return ImLerp(corners[i], corners[(i + 1) % 4], d / lengths[i]);
            };
            const float light = 1 - static_cast<float>(s) / kSteps;
            list_->AddLine(point(d0), point(d1), fade(mix(IM_COL32(255, 178, 30, 255), IM_COL32_WHITE, light), light), px(3));
        }
    }
    text(black_, px(40), ImVec2(a.x + px(55) + px(7), a.y + px(10)), IM_COL32(255, 255, 255, 255), label);
    cursor_ += px(90);
    return pressed;
}

bool Launcher::tabs(const char* const* labels, int count, int* current) {
    enter_item();
    float x = origin_.x, line_x = 0, line_w = 0;
    bool changed = false;
    for (int i = 0; i < count; ++i) {
        const ImVec2 size = measure(heading_, px(22), labels[i]);
        ImGui::SetCursorScreenPos(ImVec2(x, origin_.y + cursor_));
        ImGui::PushID(i);
        if (i == *current) claim_focus();
        if (ImGui::InvisibleButton("##tab", ImVec2(size.x, size.y + px(10)), kNavigable)) {
            *current = i;
            changed = true;
        }
        const float hot = anim(ImGui::GetItemID(), ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride) || nav_selected());
        if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        focus_frame(ImVec2(ImGui::GetItemRectMin().x - px(16), ImGui::GetItemRectMin().y - px(4)), ImGui::GetItemRectMax());
        ImGui::PopID();
        const bool on = *current == i;
        text(heading_, px(22), ImVec2(x, origin_.y + cursor_), on ? kInk : mix(kDim, kInk, hot), labels[i]);
        if (on) line_x = x - origin_.x, line_w = size.x;
        x += size.x + px(28);
    }
    ImGui::PushID(current);
    const float a = origin_.x + glide(ImGui::GetID("##line"), line_x), w = glide(ImGui::GetID("##width"), line_w);
    ImGui::PopID();
    const float line_y = origin_.y + cursor_ + measure(heading_, px(22), labels[0]).y + px(4);
    list_->AddRectFilled(ImVec2(a, line_y), ImVec2(a + w, line_y + px(4)), fade(kRed));
    cursor_ += px(48);
    // Another tab: its content fades in from the side it is on. Until the page's end (panel puts the alpha back).
    const float now = static_cast<float>(ImGui::GetTime());
    TabMotion& motion = tab_motion_.try_emplace(current, TabMotion{*current, -1, 0}).first->second;
    if (motion.shown != *current) motion = {*current, now, *current > motion.shown ? px(28) : -px(28)};
    const float enter = ease_out((now - motion.since) / 0.3f);
    page_alpha_ *= enter;
    g_alpha *= enter;
    ImGui::GetStyle().Alpha *= enter;
    origin_.x += motion.from * (1 - enter);
    return changed;
}

void Launcher::row(const char* heading, const char* detail, bool restart, float control) {
    enter_item();
    const bool next_start = restart && in_game_;
    if (next_start) detail = T().next_start;
    text(body_bold_, px(20), ImVec2(origin_.x, origin_.y + cursor_ + px(detail ? 4 : 12)), kInk, heading);
    if (!detail) return;
    // Left of the control (`control` wide): a longer detail wraps, and the row grows by the extra lines.
    const float wrap = panel_width_ - px(control + 20);
    text(body_, px(17), ImVec2(origin_.x, origin_.y + cursor_ + px(29)), next_start ? kAmber : kDim, detail, wrap);
    row_extra_ = std::max(0.0f, measure(body_, px(17), detail, wrap).y - px(22));
}

bool Launcher::segmented(const char* id, const char* const* labels, int count, int* current, const char* const* details,
                         float wide) {
    const float width = px(wide > 0 ? wide : 270), height = px(details ? 50 : 36);
    const ImVec2 a(origin_.x + panel_width_ - width, origin_.y + cursor_ + px(6));
    const float skew = height * 0.21f;  // skewed_rect's: the leaning end stays inside the column, as the sliders do
    skewed_rect(list_, a, ImVec2(a.x + width - skew, a.y + height), IM_COL32(255, 255, 255, 18), IM_COL32(255, 255, 255, 18));
    const float cell = (width - skew) / static_cast<float>(count);
    bool changed = false;
    ImGui::PushID(id);
    const float row_top = origin_.y + cursor_;
    ImGui::SetCursorScreenPos(a);
    claim_focus();
    const bool pressed = ImGui::InvisibleButton("##value", ImVec2(width, height), kNavigable);
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride);  // the mouse, not the selection
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    const int hovered_cell =
        hovered ? std::clamp(static_cast<int>((ImGui::GetIO().MousePos.x - a.x) / cell), 0, count - 1) : -1;
    int next = *current;
    if (pressed && hovered_cell >= 0) next = hovered_cell;  // the mouse; A changes nothing, left and right do
    next = std::clamp(next + value_step(), 0, count - 1);
    if (next != *current) {
        *current = next;
        changed = true;
        value_moved_frame_ = ImGui::GetFrameCount();
    }
    focus_frame(ImVec2(origin_.x - px(24), row_top), ImVec2(origin_.x + panel_width_ + px(14), row_top + px(details ? 66 : 52) + row_extra_), true);
    const ImVec2 chosen(a.x + cell * glide(ImGui::GetID("##slide"), static_cast<float>(*current)), a.y);
    skewed_rect(list_, chosen, ImVec2(chosen.x + cell, a.y + height), fade(kRed), fade(kRedDark));
    for (int i = 0; i < count; ++i) {
        const ImVec2 c(a.x + cell * static_cast<float>(i), a.y);
        ImGui::PushID(i);
        const float hot = anim(ImGui::GetID("##hot"), hovered_cell == i);
        const float on = anim(ImGui::GetID("##on"), *current == i, 16);
        ImGui::PopID();
        const ImU32 light = fade(IM_COL32(255, 255, 255, 30), hot);
        if (hot > 0.01f) skewed_rect(list_, c, ImVec2(c.x + cell, c.y + height), light, light);
        const ImVec2 size = measure(body_bold_, px(18), labels[i]);
        const ImU32 ink = mix(kDim, IM_COL32(255, 255, 255, 255), std::max(on, hot));
        if (details && details[i]) {  // a second, smaller line under the label (the lines of a resolution)
            const ImVec2 detail = measure(body_, px(14), details[i]);
            const float top = c.y + (height - size.y - detail.y) / 2;
            text(body_bold_, px(18), ImVec2(c.x + (cell - size.x) / 2 + px(3), top), ink, labels[i]);
            text(body_, px(14), ImVec2(c.x + (cell - detail.x) / 2 + px(2), top + size.y), fade(ink, 0.75f), details[i]);
        } else {
            text(body_bold_, px(18), ImVec2(c.x + (cell - size.x) / 2 + px(3), c.y + (height - size.y) / 2), ink, labels[i]);
        }
    }
    ImGui::PopID();
    cursor_ += px(details ? 72 : 58) + row_extra_;
    row_extra_ = 0;
    list_->AddLine(ImVec2(origin_.x, origin_.y + cursor_ - px(6)), ImVec2(origin_.x + panel_width_, origin_.y + cursor_ - px(6)), fade(IM_COL32(255, 255, 255, 16)));
    return changed;
}

bool Launcher::value_slider(const char* id, float* value, float minimum, float maximum, const char* format,
                            float font_size) {
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(0, 0, 0, 0));
    const bool changed = ImGui::SliderFloat(id, value, minimum, maximum, format);
    ImGui::PopStyleColor();
    char label[32];
    std::snprintf(label, sizeof(label), format, *value);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), size = measure(body_bold_, font_size, label);
    const float grab = ImGui::GetStyle().GrabMinSize, t = std::clamp((*value - minimum) / (maximum - minimum), 0.0f, 1.0f);
    const float centre = a.x + 2 + grab / 2 + t * (b.x - a.x - 4 - grab);  // ImGui's grab, 2 px in from the frame
    list_->AddRectFilled(ImVec2(a.x + 2, a.y + 2), ImVec2(centre, b.y - 2), fade(kRed, 0.22f));
    const float x = t < 0.5f ? centre + grab / 2 + px(8) : centre - grab / 2 - px(8) - size.x;
    text(body_bold_, font_size, ImVec2(x, a.y + (b.y - a.y - size.y) / 2), kInk, label);
    return changed;
}

// A slider with its label above it, at `at` and `width` wide, for two columns of values: half the rows of slider().
// It leaves cursor_ alone; the caller lays the columns out.
bool Launcher::compact_slider(const char* label, const char* id, float* value, float minimum, float maximum, ImVec2 at,
                              float width) {
    text(body_, px(17), at, fade(kDim), label);
    ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + px(22)));
    ImGui::PushItemWidth(width);
    ImGui::PushFont(body_bold_, px(16));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(8), px(3)));
    claim_focus();
    bool changed = value_slider(id, value, minimum, maximum, "%.2f", px(16));
    focus_ring();
    focus_frame(ImVec2(at.x - px(14), at.y - px(3)), ImVec2(at.x + width + px(8), at.y + px(50)), true);
    changed |= step_slider(value, minimum, maximum);
    ImGui::PopStyleVar();
    ImGui::PopFont();
    ImGui::PopItemWidth();
    return changed;
}

bool Launcher::combo(const char* id, const char* const* items, int count, int* current) {
    ImGui::SetCursorScreenPos(ImVec2(origin_.x + panel_width_ - px(270), origin_.y + cursor_ + px(8)));
    ImGui::PushItemWidth(px(270));
    ImGui::PushFont(body_bold_, px(18));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(8), px(5)));
    claim_focus();
    const bool changed = ImGui::Combo(id, current, items, count);
    focus_ring();
    focus_frame(ImVec2(origin_.x - px(24), origin_.y + cursor_), ImVec2(origin_.x + panel_width_ + px(14), origin_.y + cursor_ + px(52) + row_extra_), true);
    ImGui::PopStyleVar();
    ImGui::PopFont();
    ImGui::PopItemWidth();
    cursor_ += px(58) + row_extra_;
    row_extra_ = 0;
    list_->AddLine(ImVec2(origin_.x, origin_.y + cursor_ - px(6)), ImVec2(origin_.x + panel_width_, origin_.y + cursor_ - px(6)), fade(IM_COL32(255, 255, 255, 16)));
    return changed;
}

bool Launcher::slider(const char* id, float* value, float minimum, float maximum, const char* format) {
    const float width = px(270);
    ImGui::SetCursorScreenPos(ImVec2(origin_.x + panel_width_ - width, origin_.y + cursor_ + px(8)));
    ImGui::PushItemWidth(width);
    ImGui::PushFont(body_bold_, px(18));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(8), px(5)));
    claim_focus();
    bool changed = value_slider(id, value, minimum, maximum, format, px(18));
    focus_ring();
    changed |= step_slider(value, minimum, maximum);
    focus_frame(ImVec2(origin_.x - px(24), origin_.y + cursor_), ImVec2(origin_.x + panel_width_ + px(14), origin_.y + cursor_ + px(52) + row_extra_), true);
    ImGui::PopStyleVar();
    ImGui::PopFont();
    ImGui::PopItemWidth();
    cursor_ += px(58) + row_extra_;
    row_extra_ = 0;
    list_->AddLine(ImVec2(origin_.x, origin_.y + cursor_ - px(6)), ImVec2(origin_.x + panel_width_, origin_.y + cursor_ - px(6)), fade(IM_COL32(255, 255, 255, 16)));
    return changed;
}

void Launcher::steps(int current, int total) {
    const float gap = px(10), width = (panel_width_ - gap * static_cast<float>(total - 1)) / static_cast<float>(total);
    for (int i = 0; i < total; ++i) {
        const ImVec2 a(origin_.x + (width + gap) * static_cast<float>(i), origin_.y + cursor_);
        const ImU32 colour = i <= current ? kRed : IM_COL32(255, 255, 255, 26);
        skewed_rect(list_, a, ImVec2(a.x + width, a.y + px(5)), colour, colour, 1.0f);
    }
    cursor_ += px(26);
}

SystemInfo detect_system(HWND window) {
    SystemInfo pc;
    MONITORINFOEXW monitor{};
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &monitor)) {
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        if (EnumDisplaySettingsW(monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode)) {
            pc.width = static_cast<int>(mode.dmPelsWidth);
            pc.height = static_cast<int>(mode.dmPelsHeight);
            pc.hz = static_cast<int>(mode.dmDisplayFrequency);
        }
    }
    ComPtr<IDXGIFactory6> factory;
    ComPtr<IDXGIAdapter1> adapter;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)))) {
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        pc.gpu = utf8(desc.Description);
        pc.video_memory = desc.DedicatedVideoMemory;
        pc.dedicated = desc.DedicatedVideoMemory >= (1ull << 30);
    }
    log_line("launcher: %s, %llu MB of its own; screen %dx%d at %d Hz", pc.gpu.c_str(),
             static_cast<unsigned long long>(pc.video_memory >> 20), pc.width, pc.height, pc.hz);
    return pc;
}

// Wider than 16:9 (21:9, 32:9), with room for a few pixels; and that shape's name.
bool wider_than_16_9(const SystemInfo& pc) { return pc.height > 0 && pc.width * 9 > pc.height * 16 + pc.height / 2; }
const char* wide_name(const SystemInfo& pc) { return pc.height > 0 && pc.width >= pc.height * 3 ? "32:9" : "21:9"; }

// Whether NVIDIA DLSS runs on this PC: the helper beside the exe (upscale64.exe, with NVIDIA's DLL) answers
// --check with 0 (about 2 s: NGX starts). Its line goes to the log.
bool dlss_available() {
    const std::filesystem::path helper = program_directory() / L"upscale64.exe";
    std::error_code ignored;
    if (!std::filesystem::exists(helper, ignored)) {
        log_line("launcher: DLSS: no upscale64.exe beside the game");
        return false;
    }
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    HANDLE read = nullptr, write = nullptr;
    if (!CreatePipe(&read, &write, &inherit, 0)) return false;
    SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW startup{sizeof(startup)};
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = startup.hStdError = write;
    std::wstring command = L"\"" + helper.wstring() + L"\" --check";
    PROCESS_INFORMATION process{};
    const bool started = CreateProcessW(helper.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                        nullptr, &startup, &process);
    CloseHandle(write);
    DWORD code = 1;
    if (started) {
        char line[256] = {};
        DWORD got = 0;
        ReadFile(read, line, sizeof(line) - 1, &got, nullptr);
        line[got] = 0;
        line[std::strcspn(line, "\r\n")] = 0;
        if (WaitForSingleObject(process.hProcess, 15000) != WAIT_OBJECT_0) TerminateProcess(process.hProcess, 1);
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hProcess);
        CloseHandle(process.hThread);
        log_line("launcher: %s", line[0] ? line : "DLSS: the helper said nothing");
    }
    CloseHandle(read);
    return started && code == 0;
}

// The profiles' scale, the screen's lines over the drawn ones (as DLSS's own: Quality 1.5, Balanced 1.72, Performance 2).
constexpr float kProfileRatio[] = {1.0f, 1.5f, 1.72f, 2.0f};

// --- settings ---

// Internal resolution (render_scale): the picture's height, the game drawing 480 lines. 0, Automatic: as many lines
// as the screen has.
struct Resolution {
    float scale;
    const char *name, *lines;
};
constexpr Resolution kResolutions[] = {{0, "Auto", nullptr},        {1, "SD", "480p"},  {1.5f, "HD", "720p"},
                                       {2.25f, "Full HD", "1080p"}, {3, "2K", "1440p"}, {4.5f, "4K", "2160p"},
                                       {6, "5K", "2880p"}};
constexpr int kResolutionCount = static_cast<int>(std::size(kResolutions));

// The choice for a render_scale; an earlier version's 2 or 4 shows as the nearest one.
int resolution_index(float scale) {
    if (scale <= 0) return 0;
    int best = 1;
    for (int i = 1; i < kResolutionCount; ++i) {
        if (std::fabs(kResolutions[i].scale - scale) < std::fabs(kResolutions[best].scale - scale)) best = i;
    }
    return best;
}

int Launcher::style() const { return style_of([](const char* key) { return setting(key); }, setting("effects_advanced") != 0); }

// Leaving Custom keeps its values, and coming back to it restores them.
void Launcher::apply_style(int next) {
    const auto get = [](const char* key) { return setting(key); };
    if (style() == kStyleCustom && next != kStyleCustom) setting_save_text("custom_style", style_snapshot(get));
    if (next == kStyleCustom) {
        style_restore(setting_text("custom_style"), [this](const char* key, float value) { set_setting(key, value); });
    } else {
        for (const StyleValue& v : kStyleValues) set_setting(v.key, next == kStyleOriginal ? v.original : v.enhanced);
    }
    set_setting("effects_advanced", next == kStyleCustom ? 1.0f : 0.0f);
    renderer_set_effects(setting("effects") != 0);
}

// A style's value in words, for style_table.
std::string style_value_text(const std::string& key, float value, const SystemInfo& screen) {
    const Texts& t = T();
    char number[16];
    if (key == "widescreen") return value >= 2 ? (wider_than_16_9(screen) ? wide_name(screen) : "21:9") : value != 0 ? "16:9" : "4:3";
    if (key == "hud_style") return value != 0 ? "mc3port" : t.hud_game;
    if (key == "render_scale" && value <= 0) return in_language("Screen's", "Schermo", "Da tela", "Pantalla");
    if (key == "render_scale") return kResolutions[resolution_index(value)].lines;
    if (key == "skip_intro" || key == "sharp_2d" || key == "effects") return value != 0 ? t.on : t.off;
    if (key == "frame_rate") {
        std::snprintf(number, sizeof(number), "%.0f", value);
    } else if (key == "anisotropy") {
        std::snprintf(number, sizeof(number), "%.0fx", value);
    } else if (key == "loading_screen_seconds") {
        if (value <= 0) return t.off;
        std::snprintf(number, sizeof(number), "%g s", value);
    } else if (key == "headlights") {
        std::snprintf(number, sizeof(number), "%.0f%%", value);
    } else if (value <= 0) {
        return t.off;
    } else {
        std::snprintf(number, sizeof(number), "%.0f%%", value * 100);
    }
    return number;
}

// The three styles side by side, and under each what it sets, a setting a row: those the ready-made styles differ in,
// and those Custom has changed. Custom's column is what choosing it brings back. One item, like segmented(): left and
// right change the style, the mouse picks a column.
void Launcher::style_table() {
    static const std::pair<const char*, const char* Texts::*> kLabels[] = {
        {"frame_rate", &Texts::fps}, {"widescreen", &Texts::aspect}, {"render_scale", &Texts::scale},
        {"anisotropy", &Texts::anisotropy}, {"sharp_2d", &Texts::sharp_2d}, {"hud_style", &Texts::hud},
        {"skip_intro", &Texts::skip_intro}, {"loading_screen_seconds", &Texts::loading_screens},
        {"effects", &Texts::effects}, {"sharpen", &Texts::sharpen}, {"bloom", &Texts::bloom},
        {"bloom_threshold", &Texts::bloom_threshold}, {"saturation", &Texts::saturation}, {"contrast", &Texts::contrast},
        {"vignette", &Texts::vignette}, {"motion_blur", &Texts::motion_blur}, {"light_streaks", &Texts::light_streaks},
        {"headlights", &Texts::headlights},
        {"ambient_occlusion", &Texts::occlusion}, {"ambient_occlusion_radius", &Texts::occlusion_radius},
    };
    static_assert(std::size(kLabels) == std::size(kStyleValues));
    const Texts& t = T();
    int current = style();
    std::unordered_map<std::string, float> mine;
    for (const StyleValue& v : kStyleValues) mine[v.key] = setting(v.key);
    if (current != kStyleCustom) style_restore(setting_text("custom_style"), [&](const char* key, float value) { mine[key] = value; });
    struct Line {
        const char* label;
        std::string values[3];
    };
    std::vector<Line> lines;
    for (const StyleValue& v : kStyleValues) {
        Line line{"", {style_value_text(v.key, v.original, system_), style_value_text(v.key, v.enhanced, system_), style_value_text(v.key, mine[v.key], system_)}};
        if (line.values[0] == line.values[1] && line.values[1] == line.values[2]) continue;
        // With the modern effects off their values do not count; the speed blur and the light streaks are the game's own.
        static const std::set<std::string> kOfEffects = {"sharpen", "bloom", "bloom_threshold", "saturation", "contrast",
                                                         "vignette", "ambient_occlusion", "ambient_occlusion_radius"};
        if (kOfEffects.contains(v.key)) {
            line.values[0] = "\xE2\x80\x93";  // Original has them off
            if (mine["effects"] == 0) line.values[2] = line.values[0];
        }
        for (const auto& [key, label] : kLabels) {
            if (!std::strcmp(key, v.key)) line.label = t.*label;
        }
        lines.push_back(std::move(line));
    }

    enter_item();
    const char* names[] = {t.original, t.enhanced, t.custom};
    const char* details[] = {t.original_sub, t.enhanced_sub, t.custom_sub};
    const float labels = px(212), cell = (panel_width_ - labels) / 3, head = px(50), line_height = px(30);
    const float height = head + line_height * static_cast<float>(lines.size()) + px(10);
    const ImVec2 a(origin_.x + labels, origin_.y + cursor_);
    ImGui::PushID("##style_table");
    ImGui::SetCursorScreenPos(a);
    claim_focus();
    const bool pressed = ImGui::InvisibleButton("##value", ImVec2(cell * 3, height), kNavigable);
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride);
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    const bool selected = nav_selected();  // a lit row would cross the columns: a border on the chosen one
    const int hovered_column = hovered ? std::clamp(static_cast<int>((ImGui::GetIO().MousePos.x - a.x) / cell), 0, 2) : -1;
    int next = current;
    if (pressed && hovered_column >= 0) next = hovered_column;
    next = std::clamp(next + value_step(), 0, 2);
    if (next != current) {
        apply_style(next);
        current = next;
        value_moved_frame_ = ImGui::GetFrameCount();
    }
    const float x = a.x + cell * glide(ImGui::GetID("##slide"), static_cast<float>(current));
    list_->AddRectFilled(ImVec2(x, a.y + head), ImVec2(x + cell, a.y + height), fade(IM_COL32(255, 255, 255, 18)));
    list_->AddRectFilledMultiColor(ImVec2(x, a.y), ImVec2(x + cell, a.y + head), fade(kRed), fade(kRedDark), fade(kRedDark), fade(kRed));
    if (selected) list_->AddRect(ImVec2(x, a.y), ImVec2(x + cell, a.y + height), fade(IM_COL32(255, 255, 255, 230)), 0, 0, px(2));
    ImU32 inks[3];
    for (int i = 0; i < 3; ++i) {
        ImGui::PushID(i);
        const float hot = anim(ImGui::GetID("##hot"), hovered_column == i), on = anim(ImGui::GetID("##on"), current == i, 16);
        ImGui::PopID();
        const ImVec2 c(a.x + cell * static_cast<float>(i), a.y);
        if (hot > 0.01f) list_->AddRectFilled(c, ImVec2(c.x + cell, c.y + height), fade(IM_COL32(255, 255, 255, 14), hot));
        inks[i] = mix(kDim, IM_COL32(255, 255, 255, 255), std::max(on, hot));
        const float size = std::min(px(19), px(19) * (cell - px(10)) / measure(body_bold_, px(19), names[i]).x);
        const ImVec2 name = measure(body_bold_, size, names[i]);
        text(body_bold_, size, ImVec2(c.x + (cell - name.x) / 2, c.y + (head - name.y) / 2), inks[i], names[i]);
    }
    ImGui::PopID();
    float y = a.y + head + px(5);
    for (const Line& line : lines) {
        text(body_, px(17), ImVec2(origin_.x, y + px(4)), kDim, line.label);
        for (int i = 0; i < 3; ++i) {
            const char* value = line.values[i].c_str();
            text(body_bold_, px(17), ImVec2(a.x + cell * (static_cast<float>(i) + 0.5f) - measure(body_bold_, px(17), value).x / 2, y + px(4)),
                 inks[i], value);
        }
        y += line_height;
        list_->AddLine(ImVec2(origin_.x, y), ImVec2(origin_.x + panel_width_, y), fade(IM_COL32(255, 255, 255, 14)));
    }
    cursor_ += height + px(12);
    text(body_, px(17), ImVec2(origin_.x, origin_.y + cursor_), kInk, details[current], panel_width_);
    cursor_ += px(40);
}

// On the first page and the pause page: what is on, and the way to the settings.
void Launcher::style_summary() {
    const Texts& t = T();
    const int current = style();
    char summary[160];
    std::snprintf(summary, sizeof(summary), "%s: %s", t.style, current == kStyleOriginal ? t.original : current == kStyleEnhanced ? t.enhanced : t.custom);
    char detail[160];
    std::snprintf(detail, sizeof(detail), "%s \xC2\xB7 %.0f fps%s%s", setting("widescreen") >= 2 ? "21:9" : setting("widescreen") != 0 ? "16:9" : "4:3",
                  setting("frame_rate") >= 120 ? 120.0f : setting("frame_rate") >= 60 ? 60.0f : 30.0f, setting("effects") != 0 ? " \xC2\xB7 " : "", setting("effects") != 0 ? t.effects : "");
    if (status(true, summary, detail, t.edit, "##edit")) {
        page_ = Page::kSettings;
        settings_tab_ = 0;
        page_since_ = static_cast<float>(ImGui::GetTime());
    }
}

// The controller's own symbols in the launcher and the menu: PlayStation's for a DualSense, DualShock 4 or 3 (SDL's
// type of the first pad), or RecompLauncher's {pad} (RECOMPLAUNCHER_PAD) while none is connected. Looked up at most
// once a second.
SDL_GamepadType pad_type() {
    static ULONGLONG next = 0;
    static SDL_GamepadType type = SDL_GAMEPAD_TYPE_UNKNOWN;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return type;
    next = now + 1000;
    type = SDL_GAMEPAD_TYPE_UNKNOWN;
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        if (count > 0) type = SDL_GetGamepadTypeForID(ids[0]);
        SDL_free(ids);
    }
    wchar_t pad[16] = {};
    if (type == SDL_GAMEPAD_TYPE_UNKNOWN && GetEnvironmentVariableW(L"RECOMPLAUNCHER_PAD", pad, 16) &&
        std::wcscmp(pad, L"playstation") == 0) {
        type = SDL_GAMEPAD_TYPE_PS5;
    }
    return type;
}

bool playstation_pad() {
    const SDL_GamepadType type = pad_type();
    return type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
}

// An Xbox button's name as PlayStation calls the same button ("A" is the cross, "LB" is L1); nullptr for the others.
const char* playstation_name(const std::string& xbox) {
    static const char* const names[][2] = {
        {"A", "\xE2\x9C\x95"}, {"B", "\xE2\x97\x8B"}, {"X", "\xE2\x96\xA1"}, {"Y", "\xE2\x96\xB3"},
        {"LB", "L1"},          {"RB", "R1"},          {"White", "L1"},       {"Black", "R1"},
        {"LT", "L2"},          {"RT", "R2"},          {"Start", "Options"}};
    for (const auto& name : names) {
        if (xbox == name[0]) return name[1];
    }
    if (xbox == "Back") return pad_type() == SDL_GAMEPAD_TYPE_PS5 ? "Create" : pad_type() == SDL_GAMEPAD_TYPE_PS4 ? "Share" : "Select";
    return nullptr;
}

// A line of button names ("D-pad · A · B · LB RB · Start", "F1 · Back+Start") with the pad's own names.
std::string pad_text(const char* text) {
    if (!playstation_pad()) return text;
    std::string out, word;
    for (const char* c = text;; ++c) {
        if (*c && *c != ' ' && *c != '+') {
            word += *c;
            continue;
        }
        const char* name = playstation_name(word);
        out += name ? name : word;
        word.clear();
        if (!*c) return out;
        out += *c;
    }
}

// In the game: a setting the game or the renderer reads only at start (the rows marked "next start") has changed.
bool restart_pending() {
    for (const char* key :
         {"game_language", "frame_rate", "vsync", "widescreen", "render_scale", "upscaler", "upscaler_quality", "sharp_2d", "sharp_textures"}) {
        if (setting(key) != setting_at_start(key)) return true;
    }
    // hud_style and anisotropy apply at once, but for the redrawn pictures (hud_style 2), read at start.
    return (setting("hud_style") == 2) != (setting_at_start("hud_style") == 2);
}

// Started by RecompLauncher, mc3.exe starts the next process itself (restart_codes.h), so the one it watches lasts.
static bool supervised() {
    if (!GetEnvironmentVariableW(L"MC3_SUPERVISED", nullptr, 0)) return false;
    AllowSetForegroundWindow(ASFW_ANY);  // this window is in front: the next process's may come in front too
    return true;
}

// A new mc3.exe, with the same command line, straight into the game (MC3_SKIP_LAUNCHER); it waits for this one to
// end (MC3_RESTART_FROM, runtime.cpp) before it opens the log, the settings and the saves.
// A new mc3.exe that moves the old data folder before it opens anything there, back in the launcher.
void restart_to_move_old_data() {
    if (supervised()) {
        log_line("launcher: restart to move the old data");
        end_process(MC3_EXIT_MOVE_OLD_DATA);
    }
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring command = GetCommandLineW();
    SetEnvironmentVariableW(L"MC3_MOVE_OLD_DATA", L"1");
    SetEnvironmentVariableW(L"MC3_RESTART_FROM", std::to_wstring(GetCurrentProcessId()).c_str());
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
        log_line("launcher: restart to move the old data failed (error %lu)", GetLastError());
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    log_line("launcher: restart to move the old data");
    end_process(0);
}

// The game closes and the launcher opens again, as at the first start: settings that need a restart, the disc and your
// music can all be changed there. The command line stays (a frontend's disc is still the one shown).
void back_to_launcher() {
    if (supervised()) {
        log_line("game menu: back to the launcher");
        end_process(MC3_EXIT_BACK_TO_LAUNCHER);
    }
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring command = GetCommandLineW();
    SetEnvironmentVariableW(L"MC3_SKIP_LAUNCHER", nullptr);
    SetEnvironmentVariableW(L"MC3_SHOW_LAUNCHER", L"1");
    SetEnvironmentVariableW(L"MC3_RESTART_FROM", std::to_wstring(GetCurrentProcessId()).c_str());
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
        log_line("game menu: back to the launcher failed (error %lu)", GetLastError());
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    log_line("game menu: back to the launcher");
    end_process(0);
}

void restart_game() {
    if (supervised()) {
        log_line("game menu: restart");
        end_process(MC3_EXIT_RESTART_GAME);
    }
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring command = GetCommandLineW();
    SetEnvironmentVariableW(L"MC3_SHOW_LAUNCHER", nullptr);  // after "Back to the launcher": a restart goes straight on
    SetEnvironmentVariableW(L"MC3_SKIP_LAUNCHER", L"1");
    SetEnvironmentVariableW(L"MC3_RESTART_FROM", std::to_wstring(GetCurrentProcessId()).c_str());
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
        log_line("game menu: restart failed (error %lu)", GetLastError());
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    log_line("game menu: restart");
    end_process(0);
}

void Launcher::run_disc_dialog() {
    log_line("launcher: opening the file dialog");
    std::filesystem::path chosen;
    try {
        chosen = ask_for_disc_image(window_);
    } catch (const std::exception& e) {
        log_line("launcher: file dialog failed: %s (%s)", e.what(), typeid(e).name());
        return;
    }
    log_line("launcher: file dialog closed (%s)", chosen.empty() ? "nothing chosen" : "file chosen");
    if (chosen.empty()) return;
    std::string problem;
    if (std::optional<GameDisc> disc = check_game_disc(chosen, problem)) {
        const std::u8string path = chosen.u8string();
        setting_save_text("disc_image", std::string(path.begin(), path.end()));
        disc_ = std::move(disc);
        disc_problem_.clear();
        start_art_loader(chosen);
    } else {
        disc_problem_ = problem;
    }
}

// --- pages ---

void report_problem();

// Earlier versions kept the player's files in a hidden folder: moved only when the player says so.
void Launcher::move_data_row() {
    if (!old_data_in_use()) return;
    const Texts& t = T();
    if (status(false, t.move_heading, old_data_move_failed() ? t.move_failed : t.move_sub, t.move_button, "##move_data", true)) {
        restart_to_move_old_data();
    }
}

// Shown first at every start until the files have moved: a row among others is easy to miss.
void Launcher::page_move_data() {
    const Texts& t = T();
    title(t.move_title);
    lead(old_data_move_failed() ? t.move_failed : t.move_lead);
    if (big_button(t.move_now, "##move_now", true)) restart_to_move_old_data();
    if (small_button(t.move_later, ImVec2(origin_.x, origin_.y + cursor_), "##move_later")) {
        move_prompt_ = false;
        wizard_ = !disc_;
        page_since_ = static_cast<float>(ImGui::GetTime());
    }
    cursor_ += px(52);
}

// The chosen disc under "Disc verified": its release, as the check found it.
std::string disc_label(const GameDisc& disc) {
    return std::string("Midnight Club 3: DUB Edition Remix \xC2\xB7 Xbox \xC2\xB7 ") + (*disc.release ? disc.release : "another version");
}

void Launcher::page_play() {
    const Texts& t = T();
    title(t.ready);
    lead(t.ready_lead);
    update_row(false);
    move_data_row();
    if (crash_report_ready() && status(false, t.crash_heading, t.crash_sub, t.crash_button, "##crash_report")) report_problem();
    // It hooks the presents of the thread that also runs the emulated GPU (the log says so too, see profile.cpp).
    if (GetModuleHandleW(L"RTSSHooks.dll")) status(false, t.rtss_heading, t.rtss_sub, nullptr, nullptr);
    if (disc_) {
        if (status(true, t.disc_ok, disc_label(*disc_).c_str(), t.change, "##disc")) choose_disc();
    } else if (status(false, t.disc_none, disc_problem_.empty() ? t.disc_none_sub : disc_problem_.c_str(), t.choose_iso, "##disc")) {
        choose_disc();
    }
    status(pad_connected_, pad_connected_ ? t.pad_on : t.pad_off, pad_connected_ ? t.pad_on_sub : t.pad_off_sub, nullptr, nullptr);
    style_summary();
    if (!system_line_.empty() && status(true, t.your_pc, system_line_.c_str(), t.edit, "##pc")) {
        page_ = Page::kSettings;
        settings_tab_ = 1;  // where the automatic setup is
        page_since_ = static_cast<float>(ImGui::GetTime());
    }
    cursor_ = std::max(cursor_, view_bottom_ - origin_.y - px(130));  // Play at the foot of the column
    if (big_button(t.play, "##play", disc_.has_value())) {
        if (disc_) {
            play_ = done_ = true;
        } else {
            choose_disc();
        }
    }
}

void Launcher::page_settings() {
    const Texts& t = T();
    title(t.settings);
    // LB and RB (L1 and R1), Q and E: the previous and next tab.
    if (rebinding_ < 0 && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        const int step = key_pressed({ImGuiKey_GamepadL1, ImGuiKey_Q, ImGuiKey_PageUp})     ? 5
                         : key_pressed({ImGuiKey_GamepadR1, ImGuiKey_E, ImGuiKey_PageDown}) ? 1
                                                                                            : 0;
        if (step) {
            settings_tab_ = (settings_tab_ + step) % 6;
            if (!menu_has_focus_) focus_panel_ = true;
        }
    }
    if (settings_tab_ != 0) {  // the other tabs change the style too: its name by the title
        const int current = style();
        const std::string name = std::string(t.style) + ": " + (current == kStyleOriginal ? t.original : current == kStyleEnhanced ? t.enhanced : t.custom);
        text(body_, px(17), ImVec2(origin_.x + panel_width_ - measure(body_, px(17), name.c_str()).x, origin_.y + px(22)), kDim, name.c_str());
    }
    // Six short tabs: the screen's and the graphics' rows were one tab, longer than a 720p window.
    const char* tab_labels[] = {t.style, t.tab_display, t.tab_graphics, t.tab_effects, t.tab_game, t.tab_audio};
    tabs(tab_labels, 6, &settings_tab_);
    const char* toggle[] = {t.off, t.on};
    if (settings_tab_ == 0) {
        style_table();
    } else if (settings_tab_ == 1) {
        if (system_.height > 0 &&
            button_row(t.auto_config, auto_line_.empty() ? system_line_.c_str() : auto_line_.c_str(), t.auto_apply, "##auto")) {
            auto_line_ = apply_auto();
        }
        section(in_language("Picture", "Immagine", "Imagem", "Imagen"));
        row(t.aspect, t.aspect_sub, true);
        // The third shape always, named as the screen is when it is wider than 16:9: the launcher measures only the screen it
        // opened on, and a second, wider screen may be the one played on. On a 16:9 screen it draws as 16:9.
        const bool wide = true;
        const char* aspects[] = {"4:3", "16:9", wider_than_16_9(system_) ? wide_name(system_) : "21:9"};
        int aspect = std::clamp(static_cast<int>(setting("widescreen")), 0, wide ? 2 : 1);
        if (segmented("##aspect", aspects, wide ? 3 : 2, &aspect)) set_setting("widescreen", static_cast<float>(aspect));
        row(t.field_of_view, t.field_of_view_sub);
        float view = setting("field_of_view");
        if (slider("##field_of_view", &view, 75, 130, "%.0f%%")) set_setting("field_of_view", std::round(view));
        section(in_language("Window and smoothness", "Finestra e fluidità", "Janela e fluidez", "Ventana y fluidez"));
        row(t.window_mode, t.window_mode_sub);
        const char* modes[] = {t.windowed, t.fullscreen};
        int mode = nv2a_full_screen() ? 1 : 0;  // the window's own state: Alt+Enter and F11 change it too
        if (segmented("##mode", modes, 2, &mode)) {
            set_setting("fullscreen", static_cast<float>(mode));
            nv2a_set_full_screen(mode != 0);
        }
        char fps_detail[128];
        if (system_.hz > 0) std::snprintf(fps_detail, sizeof(fps_detail), t.fps_screen, system_.hz, system_.hz >= 119 ? 120 : 60);
        row(t.fps, system_.hz > 0 ? fps_detail : t.fps_sub, true);
        const char* rates[] = {"30", "60", "120"};
        static const float kRates[] = {30, 60, 120};
        int rate = setting("frame_rate") >= 120 ? 2 : setting("frame_rate") >= 60 ? 1 : 0;
        if (segmented("##fps", rates, 3, &rate)) set_setting("frame_rate", kRates[rate]);
        row(t.vsync, t.vsync_sub, true);
        int vsync = setting("vsync") != 0 ? 1 : 0;
        if (segmented("##vsync", toggle, 2, &vsync)) set_setting("vsync", static_cast<float>(vsync));
    } else if (settings_tab_ == 2) {
        // Upscaling, as games have it: Off, or DLSS; with DLSS a second row for its profile, which sets the
        // drawn resolution instead of the internal resolution row.
        section(in_language("Resolution", "Risoluzione", "Resolução", "Resolución"));
        const int ready = dlss_ready_.load();
        int upscaler = setting("upscaler") == 2 && ready == 1 ? 1 : 0;
        if (ready != -2) {
            row(t.upscaling, ready < 0 ? t.upscaling_checking : ready == 0 ? t.upscaling_missing : t.upscaling_sub, true);
            const char* upscalers[] = {t.off, "DLSS"};
            if (segmented("##upscaler", upscalers, ready == 1 ? 2 : 1, &upscaler)) set_setting("upscaler", upscaler ? 2.0f : 0.0f);
        }
        MONITORINFO monitor{sizeof(MONITORINFO)};
        GetMonitorInfoW(MonitorFromWindow(window_, MONITOR_DEFAULTTOPRIMARY), &monitor);
        const long screen = std::clamp<long>(monitor.rcMonitor.bottom - monitor.rcMonitor.top, 480, 2160);
        if (upscaler == 1) {
            int profile = std::clamp(static_cast<int>(setting("upscaler_quality")), 0, 3);
            char drawn[96];
            std::snprintf(drawn, sizeof(drawn), t.profile_sub, static_cast<int>(screen / kProfileRatio[profile]), static_cast<int>(screen));
            row(t.profile, drawn, true);
            const char* profiles[] = {t.profile_dlaa, t.profile_quality, t.profile_balanced, t.profile_performance};
            if (combo("##profile", profiles, 4, &profile)) set_setting("upscaler_quality", static_cast<float>(profile));
        } else {
            row(t.scale, t.scale_sub, true);
            char screen_lines[16];
            std::snprintf(screen_lines, sizeof(screen_lines), "%ldp", screen);
            // Every resolution: those above the screen's lines marked as supersampling (a sharper picture for a card
            // that can afford it, or for a second, bigger screen than the one the launcher opened on).
            const int chosen = resolution_index(setting("render_scale"));
            const long lines_on_screen = system_.height > 0 ? system_.height : screen;
            char labels[kResolutionCount][48];
            const char* names[kResolutionCount];
            int shown[kResolutionCount], count = 0, current = 0;
            for (int i = 0; i < kResolutionCount; ++i) {
                const bool fits = kResolutions[i].scale <= 0 || kResolutions[i].scale * 480 <= lines_on_screen + 8;
                const bool super = !fits;
                std::snprintf(labels[count], sizeof(labels[count]), "%s \xC2\xB7 %s%s%s", kResolutions[i].name,
                              kResolutions[i].lines ? kResolutions[i].lines : screen_lines, super ? " \xC2\xB7 " : "",
                              super ? t.supersampling : "");
                names[count] = labels[count];
                if (i == chosen) current = count;
                shown[count++] = i;
            }
            if (combo("##scale", names, count, &current)) set_setting("render_scale", kResolutions[shown[current]].scale);
        }
        section(in_language("Textures", "Texture", "Texturas", "Texturas"));
        row(t.anisotropy, nullptr);
        const char* levels[] = {"1x", "4x", "8x", "16x"};
        static const float kLevels[] = {1, 4, 8, 16};
        int level = 0;
        for (int i = 0; i < 4; ++i) {
            if (setting("anisotropy") >= kLevels[i]) level = i;
        }
        if (segmented("##anisotropy", levels, 4, &level)) set_setting("anisotropy", kLevels[level]);
        row(t.sharp_2d, t.sharp_2d_sub, true);
        int sharp = setting("sharp_2d") != 0 ? 1 : 0;
        if (segmented("##sharp_2d", toggle, 2, &sharp)) set_setting("sharp_2d", static_cast<float>(sharp));
        row(t.sharp_textures, t.sharp_textures_sub, true);
        int sharp_scene = setting("sharp_textures") != 0 ? 1 : 0;
        if (segmented("##sharp_textures", toggle, 2, &sharp_scene)) set_setting("sharp_textures", static_cast<float>(sharp_scene));
        section(in_language("Performance", "Prestazioni", "Desempenho", "Rendimiento"));
        row(t.gpu_vertices, t.gpu_vertices_sub);
        int gpu = setting("gpu_vertices") != 0 ? 1 : 0;
        if (segmented("##gpu", toggle, 2, &gpu)) set_setting("gpu_vertices", static_cast<float>(gpu));
    } else if (settings_tab_ == 3) {
        // The player's screen, apart from the effects: no style sets the first two (launcher_style.h).
        row(t.gamma, t.gamma_sub);
        float gamma = setting("gamma");
        if (slider("##gamma", &gamma, 0.8f, 1.4f, "%.2f")) set_setting("gamma", std::round(gamma * 100) / 100);
        row(t.brightness, t.brightness_sub);
        float brightness = setting("brightness");
        if (slider("##brightness", &brightness, 80, 120, "%.0f%%")) set_setting("brightness", std::round(brightness));
        row(t.headlights, t.headlights_sub);
        float headlights = setting("headlights");
        if (slider("##headlights", &headlights, 80, 160, "%.0f%%")) set_setting("headlights", std::round(headlights));
        row(t.effects, t.effects_sub);
        int modern = setting("effects") != 0 ? 1 : 0;
        if (segmented("##effects", toggle, 2, &modern)) {
            set_setting("effects", static_cast<float>(modern));
            renderer_set_effects(modern != 0);
        }
        struct Slider {
            const char* label;
            const char* key;
            float minimum, maximum;
        };
        const Slider sliders[] = {
            {t.sharpen, "sharpen", 0, 1},           {t.bloom, "bloom", 0, 1},
            {t.bloom_threshold, "bloom_threshold", 0, 1}, {t.saturation, "saturation", 0.5f, 1.5f},
            {t.contrast, "contrast", 0.8f, 1.3f},   {t.vignette, "vignette", 0, 0.5f},
            {t.motion_blur, "motion_blur", 0, 1},   {t.light_streaks, "light_streaks", 0, 1},
            {t.occlusion, "ambient_occlusion", 0, 1}, {t.occlusion_radius, "ambient_occlusion_radius", 0.5f, 2},
        };
        cursor_ += px(8);
        const float alpha = page_alpha_;
        page_alpha_ *= 1 - 0.6f * anim(ImGui::GetID("##effects_off"), !modern);  // the values count with the effects on
        const float gap = px(28), column = (panel_width_ - gap) / 2;
        for (size_t i = 0; i < std::size(sliders); ++i) {
            const Slider& s = sliders[i];
            if (i > 0 && i % 2 == 0) cursor_ += px(58);
            if (i % 2 == 0) enter_item();
            const ImVec2 at(origin_.x + static_cast<float>(i % 2) * (column + gap), origin_.y + cursor_ + px(2));
            float value = setting(s.key);
            char id[48];
            std::snprintf(id, sizeof(id), "##%s", s.key);
            if (compact_slider(s.label, id, &value, s.minimum, s.maximum, at, column)) {
                set_setting(s.key, std::round(value * 100) / 100);
            }
        }
        g_alpha = page_alpha_ = alpha;
        cursor_ += px(62);
    } else if (settings_tab_ == 4) {
        section(in_language("Language and HUD", "Lingua e HUD", "Idioma e HUD", "Idioma y HUD"));
        row(t.game_language, t.game_language_sub, true);
        // 7: Português (Brasil), a translation over the game's English (translation.cpp).
        static const int kLanguages[] = {0, 1, 4, 3, 5, 6, 7};
        const char* names[] = {t.like_windows, "English", "Fran\xC3\xA7" "ais", "Deutsch", "Espa\xC3\xB1ol", "Italiano",
                               "Portugu\xC3\xAAs (Brasil)"};
        int index = 0;
        for (int i = 0; i < 7; ++i) {
            if (static_cast<int>(setting("game_language")) == kLanguages[i]) index = i;
        }
        if (combo("##language", names, 7, &index)) set_setting("game_language", static_cast<float>(kLanguages[index]));
        row(t.hud, t.hud_sub, (setting("hud_style") == 2) != (setting_at_start("hud_style") == 2));
        // The game's (0) and mc3port's (1); the HD one (2, its pictures redrawn) is set aside for now (settings.cpp).
        const char* huds[] = {t.hud_game, "mc3port"};
        int hud = setting("hud_style") == 1 ? 1 : 0;
        if (segmented("##hud", huds, 2, &hud)) set_setting("hud_style", static_cast<float>(hud));
        if (hud == 1) {
            row(t.speed_unit, nullptr);
            const char* units[] = {"mph", "km/h"};
            int unit = setting("hud_units") != 0 ? 1 : 0;
            if (segmented("##hud_units", units, 2, &unit)) set_setting("hud_units", static_cast<float>(unit));
        }
        section(in_language("Start and loading", "Avvio e caricamenti", "Início e carregamentos", "Inicio y cargas"));
        row(t.loading_screens, t.loading_screens_sub);
        const char* durations[] = {t.off, "4 s", "8 s", "12 s"};
        // Another value from the ini file shows as the nearest choice, and stays until one is picked.
        int duration = std::clamp(static_cast<int>(std::lround(setting("loading_screen_seconds") / 4.0f)), 0, 3);
        if (segmented("##loading_screens", durations, 4, &duration)) set_setting("loading_screen_seconds", duration * 4.0f);
        if (!in_game_) {  // the films are already over
            row(t.skip_intro, t.skip_intro_sub);
            int skip = setting("skip_intro") != 0 ? 1 : 0;
            if (segmented("##skip_intro", toggle, 2, &skip)) set_setting("skip_intro", static_cast<float>(skip));
            row(t.legal_screen, t.legal_screen_sub);
            const char* legal_choices[] = {t.hud_game, "mc3port"};
            int legal = setting("legal_screen") != 0 ? 1 : 0;
            if (segmented("##legal_screen", legal_choices, 2, &legal)) set_setting("legal_screen", static_cast<float>(legal));
        }
        section(in_language("While playing", "Durante il gioco", "Durante o jogo", "Durante el juego"));
        row(t.fps_counter, t.fps_counter_sub);
        int counter = setting("fps_counter") != 0 ? 1 : 0;
        if (segmented("##fps_counter", toggle, 2, &counter)) set_setting("fps_counter", static_cast<float>(counter));
        row(t.background_pause, t.background_pause_sub);
        int pause = setting("pause_in_background") != 0 ? 1 : 0;
        if (segmented("##background_pause", toggle, 2, &pause)) set_setting("pause_in_background", static_cast<float>(pause));
        row(t.rumble, t.rumble_sub);
        float rumble = setting("rumble");
        if (slider("##rumble", &rumble, 0, 100, "%.0f%%")) {
            set_setting("rumble", std::round(rumble));
            gamepad_set_rumble_scale(setting("rumble") / 100.0f);  // in the game, from its next request
        }
    } else {
        row(t.volume, nullptr);
        float volume = setting("volume");
        if (slider("##volume", &volume, 0, 100, "%.0f")) set_setting("volume", std::round(volume));
        row(t.reverb, t.reverb_sub);
        int reverb = setting("reverb") != 0 ? 1 : 0;
        if (segmented("##reverb", toggle, 2, &reverb)) set_setting("reverb", static_cast<float>(reverb));
        if (!in_game_) {  // no launcher music in the game
            row(t.music_volume, t.music_volume_sub);
            float music = setting("launcher_music");
            if (slider("##launcher_music", &music, 0, 100, "%.0f")) set_setting("launcher_music", std::round(music));
        }
    }
    if (in_game_ && restart_pending()) {
        cursor_ += px(8);
        if (small_button(t.restart_now, ImVec2(origin_.x, origin_.y + cursor_), "##restart")) restart_game();
        cursor_ += px(48);
    }
}

// The game's cheat codes, decoded from its check (0x001923B0 compares the typed text, encoded by 0x00192350, with
// the strings at 0x00463D10), with what each sets there.
struct CheatCode {
    const char *code, *english, *italian, *portuguese, *spanish;
};
const CheatCode kCheatCodes[] = {
    {"roadtrip", "Unlocks (the same as the next two)", "Sblocca (come i due seguenti)", "Desbloqueia (o mesmo que os dois seguintes)", "Desbloquea (lo mismo que los dos siguientes)"},
    {"crosscountry", "Unlocks", "Sblocca", "Desbloqueia", "Desbloquea"},
    {"urbansprawl", "Unlocks", "Sblocca", "Desbloqueia", "Desbloquea"},
    {"ontheroad", "No damage", "Nessun danno", "Sem danos", "Sin daños"},
    {"hyperagro", "Heavier cars", "Auto pi\xC3\xB9 pesanti", "Carros mais pesados", "Coches más pesados"},
    {"dfens", "Agro special ability", "Abilit\xC3\xA0 Agro", "Habilidade Agro", "Habilidad Agro"},
    {"allin", "Zone special ability", "Abilit\xC3\xA0 Zone", "Habilidade Zone", "Habilidad Zone"},
    {"Rjnr", "Roar ability (capital R)", "Abilit\xC3\xA0 Roar (R maiuscola)", "Habilidade Roar (R maiúsculo)", "Habilidad Roar (R mayúscula)"},
    {"trythisathome", "Flaming head, on or off", "Testa in fiamme, s\xC3\xAC o no", "Cabeça em chamas, sim ou não", "Cabeza en llamas, sí o no"},
    {"getheadj", "Smiley head", "Testa sorridente", "Cabeça sorridente", "Cabeza sonriente"},
    {"getheadk", "Pumpkin head", "Testa di zucca", "Cabeça de abóbora", "Cabeza de calabaza"},
    {"getheadl", "Bunny head", "Testa di coniglio", "Cabeça de coelho", "Cabeza de conejo"},
    {"getheadm", "Snowman head", "Testa di pupazzo", "Cabeça de boneco de neve", "Cabeza de muñeco de nieve"},
    {"kubmir", "+$1 each time", "+1 $ ogni volta", "+US$ 1 a cada vez", "+1 $ cada vez"},
    {"rimbuk", "-$1 each time", "-1 $ ogni volta", "-US$ 1 a cada vez", "-1 $ cada vez"},
};

// The settings a PC like this one gets at the first start and from the Auto button, and a line saying which: the
// screen's resolution (720p on an integrated chip), its shape when wider than 16:9, 120 fps on a screen of 120 Hz with
// a card of its own. The rest stays as the player or the style set it.
std::string Launcher::apply_auto() {
    const SystemInfo& pc = system_;
    if (pc.height <= 0) return {};
    const bool wide = wider_than_16_9(pc), integrated = !pc.dedicated && pc.height > 720;
    const int rate = pc.dedicated && pc.hz >= 119 ? 120 : 60;
    set_setting("render_scale", integrated ? 1.5f : 0);
    set_setting("widescreen", wide ? 2.0f : 1.0f);
    set_setting("frame_rate", static_cast<float>(rate));
    char chosen[128], line[192];
    std::snprintf(chosen, sizeof(chosen), "%dp \xC2\xB7 %s \xC2\xB7 %d fps", integrated ? 720 : pc.height,
                  wide ? wide_name(pc) : "16:9", rate);
    log_line("launcher: automatic setup: %s", chosen);
    std::snprintf(line, sizeof(line), T().auto_done, chosen);
    return line;
}

// A row as in Settings: heading and detail on the left, the button (if any) flush right, the whole row lit when
// selected.
bool Launcher::button_row(const char* heading, const char* detail, const char* label, const char* id) {
    row(heading, detail, false, 170);
    const float top = origin_.y + cursor_;
    bool pressed = false;
    if (label) {
        const float x = origin_.x + panel_width_ - measure(body_bold_, px(18), label).x - px(28);
        pressed = small_button(label, ImVec2(x, top + px(6)), id);
    }
    focus_frame(ImVec2(origin_.x - px(24), top), ImVec2(origin_.x + panel_width_ + px(14), top + px(52) + row_extra_), true);
    cursor_ += px(58) + row_extra_;
    row_extra_ = 0;
    list_->AddLine(ImVec2(origin_.x, origin_.y + cursor_ - px(6)), ImVec2(origin_.x + panel_width_, origin_.y + cursor_ - px(6)),
                   fade(IM_COL32(255, 255, 255, 16)));
    return pressed;
}

void Launcher::page_cheats() {
    const Texts& t = T();
    title(t.cheats);
    lead(t.cheats_lead);
    if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
        key_pressed({ImGuiKey_GamepadL1, ImGuiKey_GamepadR1, ImGuiKey_Q, ImGuiKey_E, ImGuiKey_PageUp, ImGuiKey_PageDown})) {
        cheats_tab_ = 1 - cheats_tab_;
        if (!menu_has_focus_) focus_panel_ = true;
    }
    const char* tab_labels[] = {"mc3port", t.game_codes};
    tabs(tab_labels, 2, &cheats_tab_);
    if (cheats_tab_ == 1) {  // the game's own codes, to look up
        text(body_, px(17), ImVec2(origin_.x, origin_.y + cursor_), kDim, t.game_codes_lead, panel_width_);
        cursor_ += measure(body_, px(17), t.game_codes_lead, panel_width_).y + px(16);
        for (const CheatCode& c : kCheatCodes) {
            const float y = origin_.y + cursor_;
            text(body_bold_, px(18), ImVec2(origin_.x, y), kInk, c.code);
            text(body_, px(17), ImVec2(origin_.x + px(180), y + px(1)), kInk, in_language(c.english, c.italian, c.portuguese, c.spanish));
            cursor_ += px(30);
        }
        cursor_ += px(12);
        return;
    }
    // Money: with a career loaded, in the in-game menu (the game is paused, nothing else writes it meanwhile).
    if (int32_t* money = in_game_ ? career_money() : nullptr) {
        char heading[48];
        std::snprintf(heading, sizeof(heading), "%s: $%d", t.cheat_money, *money);
        // shortcut: capped at $999,999, the most the game's six-digit counters are sure to show; raise once checked.
        if (button_row(heading, t.cheat_money_sub, t.add_money, "##add_money")) {
            *money = std::min(*money + 10000, 999999);
            achievements_casual("cheats");
        }
    } else {
        button_row(t.cheat_money, t.cheats_in_game, nullptr, nullptr);  // outside the game: what there is, and where
    }
    const char* nitro = in_language("Infinite nitrous", "Nitro infinito", "Nitro infinito", "Nitro infinito");
    const char* damage = in_language("No damage", "Nessun danno", "Sem danos", "Sin daños");
    const char* ability = in_language("Special ability", "Abilit\xC3\xA0 speciale", "Habilidade especial", "Habilidad especial");
    if (!in_game_) {
        const char* where = in_language("In the in-game menu", "Dal menu durante il gioco", "No menu durante o jogo", "En el menú durante el juego");
        for (const char* name : {nitro, damage, ability}) button_row(name, where, nullptr, nullptr);
        return;
    }
    const auto choose = [this](Cheat which, const char* id, const char* const* labels, int count, int first, float wide) {
        int value = cheat(which) - first;
        if (!segmented(id, labels, count, &value, nullptr, wide)) return;
        set_cheat(which, value + first);
        achievements_casual("cheats");
    };
    const char* toggle[] = {t.off, t.on};
    row(nitro, in_language("Your bottles never run out, with at least one on any car, until the game closes",
                           "Le bombole non finiscono mai, almeno una su ogni auto, finch\xC3\xA9 il gioco resta aperto",
                           "As garrafas nunca acabam, ao menos uma em qualquer carro, até o jogo fechar",
                           "Las botellas no se acaban nunca, al menos una en cualquier coche, hasta que se cierre el juego"));
    choose(Cheat::kInfiniteNitro, "##infinite_nitro", toggle, 2, 0, 0);
    row(damage, in_language("Crashes leave no mark on any car, until the game closes",
                            "Gli urti non rovinano nessuna auto, finch\xC3\xA9 il gioco resta aperto",
                            "As batidas não danificam nenhum carro, até o jogo fechar",
                            "Los choques no dañan ningún coche, hasta que se cierre el juego"));
    choose(Cheat::kNoDamage, "##no_damage", toggle, 2, 0, 0);
    row(ability, in_language("The same for every vehicle, unlocked or not, from the next race",
                             "La stessa per ogni veicolo, anche se non sbloccata, dalla prossima gara",
                             "A mesma para todo veículo, mesmo não desbloqueada, a partir da próxima corrida",
                             "La misma para cada vehículo, aunque no esté desbloqueada, desde la próxima carrera"), false, 360);
    const char* abilities[] = {in_language("Its own", "La sua", "A dele", "La suya"), "Zone", "Agro", "Roar"};
    choose(Cheat::kAbility, "##ability", abilities, 4, -1, 360);
}

void Launcher::page_controls() {
    const Texts& t = T();
    title(t.controls);
    lead(t.controls_lead);
    const int captured = g_captured_key.exchange(0);
    if (rebinding_ >= 0 && captured) {
        if (captured > 0) bind_key(static_cast<PadInput>(rebinding_), captured);  // -1: Esc, cancelled
        rebinding_ = -1;
    }
    if (rebinding_ >= 0 && (ImGui::IsMouseClicked(0) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight))) {  // a click elsewhere or B
        g_capturing = false;
        rebinding_ = -1;
        cancel_frame_ = ImGui::GetFrameCount();
    }
    if (rebinding_ >= 0 && ImGui::GetTime() - rebinding_since_ > 6) {  // forgotten
        g_capturing = false;
        rebinding_ = -1;
    }
    const int tab_before = controls_tab_;
    if (rebinding_ < 0 && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
        key_pressed({ImGuiKey_GamepadL1, ImGuiKey_GamepadR1, ImGuiKey_Q, ImGuiKey_E, ImGuiKey_PageUp, ImGuiKey_PageDown})) {
        controls_tab_ = 1 - controls_tab_;
        if (!menu_has_focus_) focus_panel_ = true;
    }
    const char* tab_labels[] = {t.tab_keys, t.system_keys};
    tabs(tab_labels, 2, &controls_tab_);
    if (controls_tab_ != tab_before) {
        rebinding_ = -1;
        g_capturing = false;
    }
    if (controls_tab_ == 1) {
        // The port's own keys, not rebindable.
        const char* enter = in_language("Enter", "Invio", "Enter", "Intro");
        char alt_enter[32];
        std::snprintf(alt_enter, sizeof(alt_enter), "F11 \xC2\xB7 Alt+%s", enter);
        char navigation[48];
        std::snprintf(navigation, sizeof(navigation), "%s \xC2\xB7 %s \xC2\xB7 Esc \xC2\xB7 Q E", in_language("Arrows", "Frecce", "Setas", "Flechas"), enter);
        const std::string menu_keys = pad_text("F1 \xC2\xB7 Back+Start"), pad_keys = pad_text(t.pad_keys);
        const char* system[][2] = {{menu_keys.c_str(), t.menu_key}, {alt_enter, t.full_screen_key}, {"F10", t.effects_key},
                                   {navigation, t.launcher_keys}, {pad_keys.c_str(), t.pad_menu_keys}};
        float widest = 0;
        for (const auto& [keys, action] : system) widest = std::max(widest, measure(body_bold_, px(18), keys).x);
        const float action_x = origin_.x + widest + px(34), wrap = origin_.x + panel_width_ - action_x;
        for (const auto& [keys, action] : system) {
            const float action_h = measure(body_, px(19), action, wrap).y, line = std::max(px(44), action_h + px(16));
            const ImVec2 size = measure(body_bold_, px(18), keys);
            const ImVec2 a(origin_.x, origin_.y + cursor_ + px(3));
            list_->AddRectFilled(a, ImVec2(a.x + size.x + px(18), a.y + line - px(8)), fade(IM_COL32(255, 255, 255, 14)));
            text(body_bold_, px(18), ImVec2(a.x + px(9), a.y + (line - px(8) - size.y) / 2), kInk, keys);
            text(body_, px(19), ImVec2(action_x, a.y + (line - px(8) - action_h) / 2), kInk, action, wrap);
            cursor_ += line;
        }
        cursor_ += px(14);
        const ImVec2 note = measure(body_, px(18), t.pads_note, panel_width_);
        text(body_, px(18), ImVec2(origin_.x, origin_.y + cursor_), kDim, t.pads_note, panel_width_);
        cursor_ += note.y + px(8);
        return;
    }
    const float row_height = px(36), column = panel_width_ / 2 + px(10);
    for (int i = 0; i < kPadInputs; ++i) {
        const KeyBinding& binding = key_binding(static_cast<PadInput>(i));
        const float x = origin_.x + (i % 2 ? column : 0.0f), y = origin_.y + cursor_ + row_height * static_cast<float>(i / 2);
        const float cell = panel_width_ / 2 - px(10);
        const float icon_h = px(22), icon_w = pad_icon(list_, binding.button, ImVec2(0, 0), icon_h, false);
        pad_icon(list_, binding.button, ImVec2(x + (px(44) - icon_w) / 2, y + (row_height - icon_h) / 2), icon_h);
        const bool waiting = rebinding_ == i;
        const std::string key = waiting ? t.press_key : key_name(bound_key(static_cast<PadInput>(i)));
        const ImVec2 key_size = measure(body_bold_, px(16), key.c_str());
        const ImVec2 box_a(x + cell - std::max(px(60), key_size.x + px(18)), y + px(3)), box_b(x + cell, y + row_height - px(3));
        list_->PushClipRect(ImVec2(x + px(54), y), ImVec2(box_a.x - px(6), y + row_height), true);  // never under the key box
        text(body_, px(17), ImVec2(x + px(54), y + (row_height - measure(body_, px(17), "A").y) / 2), kInk, in_language(binding.english, binding.italian, binding.portuguese, binding.spanish));
        list_->PopClipRect();
        ImGui::SetCursorScreenPos(box_a);
        ImGui::PushID(i);
        claim_focus();
        if (ImGui::InvisibleButton("##key", ImVec2(box_b.x - box_a.x, box_b.y - box_a.y), kNavigable)) {
            rebinding_ = i;
            rebinding_since_ = static_cast<float>(ImGui::GetTime());
            g_captured_key = 0;
            g_capturing = true;
        }
        const float hot = anim(ImGui::GetItemID(), ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride) || nav_selected() || waiting);
        if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        focus_frame(box_a, box_b);
        ImGui::PopID();
        list_->AddRectFilled(box_a, box_b, fade(mix(IM_COL32(255, 255, 255, 14), kRed, hot * (waiting ? 0.8f : 0.35f))));
        text(body_bold_, px(16), ImVec2(box_b.x - key_size.x - px(9), y + (row_height - key_size.y) / 2), kInk, key.c_str());
    }
    cursor_ += row_height * static_cast<float>((kPadInputs + 1) / 2) + px(12);
    if (small_button(t.reset_keys, ImVec2(origin_.x, origin_.y + cursor_), "##reset_keys")) ask(Confirm::kKeys);
    cursor_ += px(52);
}

// The update notice: on the first page only when there is a newer version, on About always. An installed copy
// (the setup's uninstaller next to mc3.exe) downloads and checks the new installer, which the player then starts; where
// that cannot be done or fails, the browser downloads it. A portable copy opens the release page.
void Launcher::update_row(bool always) {
    const Texts& t = T();
    int state, download;
    std::string version, url, setup_url;
    {
        std::lock_guard<std::mutex> lock(updates_.mutex);
        state = updates_.state;
        download = updates_.download;
        version = updates_.version;
        url = updates_.url;
        setup_url = updates_.setup_url;
    }
    if (setting("check_updates") == 0 || state == 3 || (!always && state != 2)) return;
    if (state != 2) {
        status(true, state == 0 ? t.checking : t.up_to_date, "", nullptr, nullptr);
        return;
    }
    char found[96];
    std::snprintf(found, sizeof(found), t.update_found, version.c_str());
    const bool by_setup = installed_copy() && !setup_url.empty();
    const bool here = self_update() && download != 3;
    if (download == 1) {
        status(false, t.downloading, found, nullptr, nullptr, true);
    } else if (download == 2) {
        if (status(true, t.update_ready, found, t.update_install_small, "##update")) install_requested_ = true;
    } else if (status(false, download == 3 ? t.update_failed : found,
                      here ? t.update_install_sub : by_setup ? t.update_browser_sub : t.update_sub,
                      by_setup ? t.update_now : t.open, "##update", download != 3)) {
        if (here) {
            start_update_download();
        } else {
            ShellExecuteA(nullptr, "open", (by_setup ? setup_url : url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
}

// A newer release is known: the first page and the guide show the notice at the top, the side menu marks About.
bool Launcher::update_available() {
    if (setting("check_updates") == 0) return false;
    std::lock_guard<std::mutex> lock(updates_.mutex);
    return updates_.state == 2;
}

// Installed with the setup (its uninstaller next to mc3.exe), or MC3_UPDATE_TEST.
bool Launcher::installed_copy() {
    std::error_code ignored;
    return update_test() || (!portable_mode() && std::filesystem::exists(program_directory() / "unins000.exe", ignored));
}

// Whether the launcher itself can download and start the update: an installed copy of a signed program, a release with
// its installer and SHA256SUMS. Never from the game's menu: the setup would replace what is running.
bool Launcher::self_update() {
    if (in_game_ || !installed_copy()) return false;
    std::lock_guard<std::mutex> lock(updates_.mutex);
    return updates_.can_install && !updates_.setup_url.empty() && !updates_.sums_url.empty();
}

void Launcher::start_update_download() {
    {
        std::lock_guard<std::mutex> lock(updates_.mutex);
        if (updates_.download == 1) return;
        updates_.download = 1;
        updates_.received = updates_.size = 0;
    }
    if (download_thread_.joinable()) download_thread_.join();  // an earlier one, finished
    updates_.cancel = false;
    download_thread_ = std::thread(download_update, &updates_);
}

// The player pressed Install: the installer, which waited in %TEMP%, is checked again and started, and the launcher
// closes so that it can replace the program's files. Should Windows refuse to start it, Explorer shows it instead.
// Called between frames: ShellExecute sends messages to our window, whose thread waits for the UI lock a frame holds.
void Launcher::install_update() {
    std::filesystem::path setup;
    {
        std::lock_guard<std::mutex> lock(updates_.mutex);
        setup = updates_.setup_file;
    }
    if (!same_publisher(setup, program_file())) {
        log_line("launcher: update: the saved installer no longer passes the check");
        std::lock_guard<std::mutex> lock(updates_.mutex);
        updates_.download = 3;
        return;
    }
    const HINSTANCE started = ShellExecuteW(window_, L"open", setup.c_str(), nullptr, setup.parent_path().c_str(), SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(started) <= 32) {
        const std::wstring argument = L"/select,\"" + setup.wstring() + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", argument.c_str(), nullptr, SW_SHOWNORMAL);
    }
    log_line("launcher: update: %s the installer, closing", reinterpret_cast<INT_PTR>(started) > 32 ? "started" : "showing");
    done_ = true;
}

// The new version's notice, over the first page once per start: what is new, then Update (the download with its
// progress, then Install; or the browser's download) or the release page (a portable copy), or Later.
void Launcher::page_update() {
    const Texts& t = T();
    int download;
    uint64_t received, size;
    std::string version, url, setup_url;
    std::vector<std::string> points;
    {
        std::lock_guard<std::mutex> lock(updates_.mutex);
        download = updates_.download;
        received = updates_.received, size = updates_.size;
        version = updates_.version, url = updates_.url, setup_url = updates_.setup_url;
        points = updates_.points;
    }
    title(t.update_title);
    char line[256];
    std::snprintf(line, sizeof(line), t.update_lead, version.c_str());
    lead(line);
    for (const std::string& point : points) {
        const float wrap = panel_width_ - px(24);
        const ImVec2 at(origin_.x, origin_.y + cursor_), point_size = measure(body_, px(18), point.c_str(), wrap);
        list_->AddRectFilled(ImVec2(at.x + px(2), at.y + px(9)), ImVec2(at.x + px(9), at.y + px(16)), fade(kRed));
        text(body_, px(18), ImVec2(at.x + px(24), at.y), kInk, point.c_str(), wrap);
        cursor_ += point_size.y + px(10);
    }
    cursor_ += px(8);
    if (download == 1) {
        std::snprintf(line, sizeof(line), t.update_progress, received / 1048576.0, size / 1048576.0);
        status(false, t.downloading, size ? line : "", nullptr, nullptr, true);
        if (size) {  // the bar under the row
            const float y = origin_.y + cursor_ - px(14), fraction = std::min(1.0f, static_cast<float>(received) / size);
            list_->AddRectFilled(ImVec2(origin_.x, y), ImVec2(origin_.x + panel_width_, y + px(4)), fade(IM_COL32(255, 255, 255, 30)));
            list_->AddRectFilled(ImVec2(origin_.x, y), ImVec2(origin_.x + panel_width_ * fraction, y + px(4)), fade(kRed));
        }
        return;  // no Later while it downloads: the download goes on in any case
    }
    if (download == 2) {
        if (big_button(t.update_install, "##update_install", true)) install_requested_ = true;
        lead(t.update_install_note);
    } else {
        if (download == 3) status(false, t.update_failed, "", nullptr, nullptr);
        const bool installed = installed_copy();
        if (download != 3 && self_update()) {
            if (big_button(t.update_big, "##update_big", true)) start_update_download();
        } else if (installed && !setup_url.empty()) {
            if (big_button(t.update_big, "##update_big", true)) ShellExecuteA(nullptr, "open", setup_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            lead(t.update_browser_note);
        } else {
            if (big_button(t.update_page, "##update_page", true)) ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            if (!installed) lead(t.update_portable_note);
        }
    }
    if (small_button(t.update_later, ImVec2(origin_.x, origin_.y + cursor_), "##update_later")) {
        update_prompt_ = false;
        page_since_ = static_cast<float>(ImGui::GetTime());
    }
    cursor_ += px(52);
}

// Where the game keeps its profiles, as on the Xbox's hard disk (54540079 is the game's title ID). Before the first save
// only the disk's folder exists.
void show_saves() {
    const std::filesystem::path disk = data_directory() / "xbox_hdd", saves = disk / "Partition1" / "UDATA" / "54540079";
    std::error_code ignored;
    std::filesystem::create_directories(disk, ignored);
    const std::filesystem::path folder = std::filesystem::exists(saves, ignored) ? saves : disk;
    ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// The mods folder (kernel_io.cpp, archive_mods.h), made empty the first time.
void show_mods() {
    const std::filesystem::path folder = data_directory() / "mods";
    std::error_code ignored;
    std::filesystem::create_directories(folder, ignored);
    ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// mc3port.log selected in Explorer, or the report of a crash when there is a new one.
void show_log() {
    const std::filesystem::path file = crash_report_ready() ? crash_report_path() : log_directory() / "mc3port.log";
    const std::wstring argument = L"/select,\"" + file.wstring() + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", argument.c_str(), nullptr, SW_SHOWNORMAL);
}

// How it is installed, as the form names it. GitHub does not fill a dropdown from the address, so it goes in "System".
const char* install_kind() {
    if (GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version")) return "Linux, Wine or Proton (portable zip)";
    if (GetEnvironmentVariableW(L"RECOMPLAUNCHER", nullptr, 0)) return "RecompLauncher";
    std::error_code ignored;
    if (!portable_mode() && std::filesystem::exists(program_directory() / "unins000.exe", ignored)) return "Installer";
    return "Portable zip";
}

// The issue form (.github/ISSUE_TEMPLATE/bug_report.yml) takes its fields from the address: the version, how it is
// installed with the machine as the log's first lines describe it and, after a crash, the crash in a few lines; the
// log to attach is shown too. Sending stays with the player, signed in on GitHub.
void report_problem() {
    std::string system;
    if (std::FILE* file = _wfopen((log_directory() / "mc3port.log").c_str(), L"r")) {
        char line[512];
        for (int i = 0; i < 80 && std::fgets(line, sizeof(line), file); ++i) {
            line[std::strcspn(line, "\r\n")] = 0;
            const char* text = without_stamp(line);
            if (std::strncmp(text, "host: ", 6) != 0 || std::strstr(text, "(software)")) continue;
            std::string host = text + 6;
            // Windows' version texts reach the log in the ANSI code page ("Microsoft® Windows®"), and GitHub answers an
            // address that is not UTF-8 with HTTP 400 (mc3port discussion 44): such a line is made UTF-8 here.
            if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, host.c_str(), -1, nullptr, 0)) {
                wchar_t wide[512] = {};
                char converted[1536] = {};
                MultiByteToWideChar(CP_ACP, 0, host.c_str(), -1, wide, 512);
                WideCharToMultiByte(CP_UTF8, 0, wide, -1, converted, sizeof(converted), nullptr, nullptr);
                host = converted;
            }
            if (!system.empty()) system += "; ";
            system += host;
        }
        std::fclose(file);
    }
    const auto encode = [](const std::string& text) {
        std::string encoded;
        for (const unsigned char c : text) {
            char escape[4];
            std::snprintf(escape, sizeof(escape), "%%%02X", c);
            encoded += std::isalnum(c) || std::strchr("-._~", c) ? std::string(1, static_cast<char>(c)) : escape;
        }
        return encoded;
    };
    const std::string url = std::string("https://github.com/") + kRepository +
                            "/issues/new?template=bug_report.yml&version=" + encode(MC3PORT_VERSION) +
                            "&system=" + encode(std::string(install_kind()) + "; " + system) +
                            (crash_summary().empty() ? std::string()
                                                     : "&what=" + encode("The game crashed.") +
                                                           "&log=" + encode(crash_summary()));
    ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    show_log();
}

void Launcher::page_about() {
    const Texts& t = T();
    title(t.about);
    lead(t.about_lead);
    // Two tabs: mc3port (its author's GitHub, the tools) and the credits of what others made.
    if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
        key_pressed({ImGuiKey_GamepadL1, ImGuiKey_GamepadR1, ImGuiKey_Q, ImGuiKey_E, ImGuiKey_PageUp, ImGuiKey_PageDown})) {
        about_tab_ = 1 - about_tab_;
        if (!menu_has_focus_) focus_panel_ = true;
    }
    const char* tab_labels[] = {"mc3port", t.credits_tab};
    tabs(tab_labels, 2, &about_tab_);
    const auto open_url = [](const char* url) { ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL); };
    if (about_tab_ == 1) {
        if (status(true, "Portugu\xC3\xAAs (Brasil)", t.translation_credit, "Nexus Mods", "##translation")) {
            open_url("https://www.nexusmods.com/midnightclub3dubeditionremix/mods/46");
        }
        if (status(true, "Dear ImGui", "Omar Cornut \xC2\xB7 MIT", "GitHub", "##imgui")) open_url("https://github.com/ocornut/imgui");
        if (status(true, "SDL", "Sam Lantinga \xC2\xB7 zlib", "GitHub", "##sdl")) open_url("https://github.com/libsdl-org/SDL");
        status(true, "ElevenLabs Music", "CC BY 4.0", nullptr, nullptr);  // the launcher's music
        return;
    }
    update_row(true);
    char heading[64];
    std::snprintf(heading, sizeof(heading), "mc3port %s", MC3PORT_VERSION);
    if (status(true, heading, t.credits, "GitHub", "##github")) open_url((std::string("https://github.com/") + kRepository).c_str());
    if (status(true, t.saves, t.saves_sub, t.open, "##saves")) show_saves();
    if (status(true, t.mods, t.mods_sub, t.open, "##mods")) show_mods();
    if (status(true, t.logs, t.logs_sub, t.open, "##logs")) show_log();
    if (status(true, t.report, t.report_sub, t.open, "##report")) report_problem();
    // Never needed to play, and it buys nothing (README, "Supporting the project"): a row among the others, no reminders.
    if (status(true, t.support, t.support_sub, "Ko-fi", "##kofi")) {
        ShellExecuteA(nullptr, "open", "https://ko-fi.com/sicksartori", nullptr, nullptr, SW_SHOWNORMAL);
    }
    cursor_ += px(8);
    const ImVec2 size = measure(body_, px(16), t.legal, panel_width_);
    text(body_, px(16), ImVec2(origin_.x, origin_.y + cursor_), kDim, t.legal, panel_width_);
    cursor_ += size.y + px(10);
}

void Launcher::page_wizard() {
    if (move_prompt_) {
        page_move_data();
        return;
    }
    const Texts& t = T();
    steps(wizard_step_, 2);
    if (wizard_step_ == 0) {
        title(t.welcome);
        lead(t.welcome_lead);
        update_row(false);
        move_data_row();
        if (disc_) {
            if (status(true, t.disc_ok, disc_label(*disc_).c_str(), t.change, "##disc")) choose_disc();
        } else {
            status(false, t.disc_none, disc_problem_.empty() ? t.disc_none_sub : disc_problem_.c_str(), nullptr, nullptr);
        }
        if (big_button(disc_ ? t.next : t.choose_iso, "##next", disc_.has_value())) {
            if (disc_) {
                wizard_step_ = 1;
                focus_panel_ = true;
                page_since_ = static_cast<float>(ImGui::GetTime());
            } else {
                choose_disc();
            }
        }
    } else if (wizard_step_ == 1) {
        title(t.style_title);
        lead(t.style_lead);
        style_table();
        if (big_button(t.next, "##next", false)) {
            if (settings_file_new() && style() != kStyleOriginal) apply_auto();  // the style's own fps and shape fitted
            wizard_ = false;  // the menu next, with every page, not straight into the game
            page_ = Page::kPlay;
            focus_panel_ = true;
            page_since_ = static_cast<float>(ImGui::GetTime());
        }
    }
}

// --- one frame ---

void Launcher::frame(float now, float dt) {
    const Texts& t = T();
    const ImVec2 screen(static_cast<float>(width_), static_cast<float>(height_));
    ImDrawList* back = ImGui::GetBackgroundDrawList();

    // Light trails on three planes, and rain, over the background. Nearer trails run lower, thicker, brighter and
    // quicker; with the music louder they come more often and faster.
    const auto random = [] { return static_cast<float>(std::rand()) / RAND_MAX; };
    beat_ += ((music_ ? music_->loudness() : 0.0f) - beat_) * std::min(1.0f, dt * 12);
    if (random() < dt * (4 + 10 * beat_)) {
        const float pick = random(), depth = 0.25f + 0.375f * static_cast<float>(std::rand() % 3);
        const ImU32 colour = pick < 0.55f ? IM_COL32(255, 64, 64, 255) : pick < 0.8f ? IM_COL32(255, 210, 122, 255) : IM_COL32(255, 255, 255, 255);
        trails_.push_back({-px(300), screen.y * (0.5f + 0.38f * depth + 0.05f * random()), px((900 + 2200 * depth) * (0.85f + 0.3f * random())),
                           px(140 + 420 * depth), depth, colour});
    }
    for (Trail& trail : trails_) {
        trail.x += trail.speed * dt * (1 + 1.2f * beat_);
        const ImU32 colour = (trail.colour & ~IM_COL32_A_MASK) | (static_cast<ImU32>(255 * (0.35f + 0.65f * trail.depth)) << IM_COL32_A_SHIFT);
        back->AddRectFilledMultiColor(ImVec2(trail.x - trail.length, trail.y), ImVec2(trail.x, trail.y + px(1 + 2.5f * trail.depth)),
                                      colour & ~IM_COL32_A_MASK, colour, colour, colour & ~IM_COL32_A_MASK);
    }
    trails_.erase(std::remove_if(trails_.begin(), trails_.end(), [&](const Trail& trail) { return trail.x - trail.length > screen.x; }),
                  trails_.end());
    if (drops_.size() != 140) {
        drops_.clear();
        for (int i = 0; i < 140; ++i) {
            drops_.push_back(ImVec4(screen.x * std::rand() / RAND_MAX, screen.y * std::rand() / RAND_MAX,
                                    10 + 12.0f * std::rand() / RAND_MAX, 0));
        }
    }
    for (ImVec4& drop : drops_) {
        const float speed = px(drop.z) * 60;
        drop.y += speed * dt;
        drop.x -= speed * 0.25f * dt;
        if (drop.y > screen.y) {
            drop.y = -px(20);
            drop.x = screen.x * 1.2f * std::rand() / RAND_MAX;
        }
        back->AddLine(ImVec2(drop.x, drop.y), ImVec2(drop.x - px(drop.z) * 0.25f, drop.y + px(drop.z)), IM_COL32(220, 220, 225, 34));
    }

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(screen);
    ImGui::Begin("##launcher", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    list_ = ImGui::GetWindowDrawList();
    const float since = now - start_time_;
    g_confirming = confirming();

    header(since);

    // Menu (hidden during the first-run guide).
    if (!wizard_) {
        const char* labels[] = {t.play, t.settings, t.controls, t.menu_music, t.about, t.quit};
        const Page targets[] = {Page::kPlay, Page::kSettings, Page::kControls, Page::kMusic, Page::kAbout, Page::kQuit};
        side_menu(now, since, labels, targets, 6);
    }
    if (page_ != Page::kMusic) loading_cache_valid_ = false;
    if (page_ != Page::kMusic || music_section_ != 1) preview_.stop();
    panel(now, since);
    bottom_bar(since);
    g_alpha = 1;
    ImGui::End();
    if (confirming()) {
        confirm_dialog();
    } else {
        after_frame(now, since);
    }
}

// The logo (from the disc) or the name, and the port's tag under it.
void Launcher::header(float since) {
    g_alpha = ease_out(since / 1.0f);
    const ImVec2 logo_at(px(86), px(54) - px(30) * (1 - g_alpha));
    if (logo_) {
        list_->AddImage(ImTextureRef(reinterpret_cast<ImTextureID>(logo_.Get())), logo_at, ImVec2(logo_at.x + px(460), logo_at.y + px(115)),
                        ImVec2(0, 0), ImVec2(1, 1), fade(IM_COL32_WHITE));
    } else {
        text(black_, px(64), logo_at, kInk, "MIDNIGHT CLUB 3");
        text(heading_, px(26), ImVec2(logo_at.x + px(4), logo_at.y + px(66)), kRed, "DUB EDITION REMIX");
    }
    std::string tag;
    for (const char* c = "MC3PORT \xC2\xB7 PC"; *c; ++c) tag += *c;
    g_alpha = ease_out((since - 0.2f) / 0.8f);
    float tag_x = px(108);  // in line with the menu's names
    for (size_t i = 0; i < tag.size(); ++i) {  // letter-spaced
        const size_t length = (static_cast<unsigned char>(tag[i]) >= 0xC0) ? 2 : 1;
        const std::string letter = tag.substr(i, length);
        text(italic_, px(16), ImVec2(tag_x, px(186)), kRed, letter.c_str());
        tag_x += measure(italic_, px(16), letter.c_str()).x + px(6);
        i += length - 1;
    }
}

// The current page in a column on the right, from the top of the window to the bottom bar, sliding in; a page longer
// than the column scrolls.
void Launcher::panel(float now, float since) {
    const float enter = ease_out((now - page_since_) / 0.45f);
    page_alpha_ = g_alpha = enter * ease_out((since - 0.3f) / 0.6f);
    panel_width_ = px(560);
    const float column_width = panel_width_ + px(84);
    const float panel_x = static_cast<float>(width_) - column_width + px(50) * (1 - enter);
    const float bar_y = static_cast<float>(height_) - px(56), top = px(72);
    view_top_ = px(3);
    view_bottom_ = bar_y;
    // Another page, tab or guide step starts at its top.
    const int tab = wizard_ ? 10 + wizard_step_
                    : page_ == Page::kSettings ? settings_tab_ : page_ == Page::kControls ? controls_tab_
                    : page_ == Page::kCheats ? cheats_tab_ : page_ == Page::kAbout ? about_tab_ : 0;
    if (page_ != scroll_page_ || tab != scroll_tab_) {
        scroll_page_ = page_;
        scroll_tab_ = tab;
        scroll_ = scroll_target_ = 0;
    }
    origin_ = ImVec2(panel_x + px(40), top - scroll_);
    cursor_ = 0;
    item_count_ = 0;
    item_shift_ = 0;
    list_->ChannelsSplit(2);
    row_marked_ = row_hovered_ = false;
    // A page with a big button: that one is selected first, not the small ones above it.
    status_keeps_focus_ = wizard_ ? !move_prompt_ && wizard_step_ == 0 : page_ == Page::kPlay;
    list_->ChannelsSetCurrent(1);
    // Rows scrolled out of the column are neither drawn nor hovered.
    ImGui::PushClipRect(ImVec2(panel_x, view_top_), ImVec2(panel_x + column_width, view_bottom_), true);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_alpha);
    const float panel_alpha = page_alpha_;  // a tab changed fades its content only
    if (!update_prompt_shown_ && !wizard_ && !in_game_ && update_available()) {
        update_prompt_ = update_prompt_shown_ = true;
        update_prompt_page_ = page_;
        page_since_ = now;
        focus_panel_ = true;  // Update already selected: one press of A
    }
    if (update_prompt_ && page_ != update_prompt_page_) update_prompt_ = false;
    if (update_prompt_ && !wizard_) {
        page_update();
    } else if (wizard_) {
        page_wizard();
    } else {
        switch (page_) {
            case Page::kPlay: in_game_ ? page_paused() : page_play(); break;
            case Page::kSettings: page_settings(); break;
            case Page::kControls: page_controls(); break;
            case Page::kCheats: page_cheats(); break;
            case Page::kAbout: page_about(); break;
            case Page::kMusic: page_music(); break;
            case Page::kLauncher:
            case Page::kQuit: break;  // no page: confirm_dialog
        }
    }
    ImGui::PopStyleVar();
    origin_.y -= item_shift_;
    item_shift_ = 0;
    g_alpha = page_alpha_ = panel_alpha;

    // Scrolling: the wheel over the column, and a newly selected row brought into sight.
    const float overflow = std::max(0.0f, top + cursor_ + px(24) - view_bottom_);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (!g_confirming && mouse.x >= panel_x && mouse.y < view_bottom_ && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        scroll_target_ -= ImGui::GetIO().MouseWheel * px(90);
    }
    const ImGuiID nav_id = ImGui::GetCurrentContext()->NavId;
    if (row_marked_ && nav_id != scrolled_to_) {
        scrolled_to_ = nav_id;
        if (row_b_.y > view_bottom_ - px(24)) scroll_target_ = scroll_ + row_b_.y - (view_bottom_ - px(24));
        if (row_a_.y < top) {
            scroll_target_ = scroll_ - (top - row_a_.y);
            if (scroll_target_ < top) scroll_target_ = 0;  // near the top: the whole top, title included
        }
    }
    scroll_target_ = std::clamp(scroll_target_, 0.0f, overflow);
    scroll_ += (scroll_target_ - scroll_) * std::min(1.0f, ImGui::GetIO().DeltaTime * 14);
    if (std::fabs(scroll_target_ - scroll_) < 0.5f) scroll_ = scroll_target_;
    // More above or below: the column's colour over the edge, and a thin bar for where the page is.
    if (overflow > 0) {
        const ImU32 shade = fade(IM_COL32(12, 12, 14, 240)), clear = fade(IM_COL32(12, 12, 14, 0));
        const float edge = px(48), right = panel_x + column_width;
        if (scroll_ > 1) list_->AddRectFilledMultiColor(ImVec2(panel_x, view_top_), ImVec2(right, view_top_ + edge), shade, shade, clear, clear);
        if (scroll_ < overflow - 1) list_->AddRectFilledMultiColor(ImVec2(panel_x, view_bottom_ - edge), ImVec2(right, view_bottom_), clear, clear, shade, shade);
        const float track_a = top, track_b = view_bottom_ - px(16), track = track_b - track_a;
        const float thumb = track * (view_bottom_ - top) / (view_bottom_ - top + overflow);
        const float thumb_y = track_a + (track - thumb) * (scroll_ / overflow);
        list_->AddRectFilled(ImVec2(right - px(14), track_a), ImVec2(right - px(11), track_b), fade(IM_COL32(255, 255, 255, 20)));
        list_->AddRectFilled(ImVec2(right - px(14), thumb_y), ImVec2(right - px(11), thumb_y + thumb), fade(kRed));
    }
    ImGui::PopClipRect();

    list_->ChannelsSetCurrent(0);  // under the page's widgets
    const ImVec2 pa(panel_x, 0), pb(panel_x + column_width, bar_y);
    list_->AddRectFilled(pa, pb, fade(IM_COL32(12, 12, 14, 214)));
    list_->AddLine(pa, ImVec2(pa.x, pb.y), fade(IM_COL32(255, 255, 255, 20)), px(1));
    list_->AddRectFilled(pa, ImVec2(pb.x, pa.y + px(3)), fade(kRed));
    list_->PushClipRect(ImVec2(panel_x, view_top_), ImVec2(pb.x, view_bottom_), true);
    if (row_marked_) {
        const ImVec4 to(row_a_.x - panel_x, row_a_.y - origin_.y, row_b_.x - panel_x, row_b_.y - origin_.y);
        mark_ = mark_shown_ ? ImLerp(mark_, to, std::min(1.0f, ImGui::GetIO().DeltaTime * 22)) : to;
        const ImVec2 a(panel_x + mark_.x, origin_.y + mark_.y), b(panel_x + mark_.z, origin_.y + mark_.w);
        list_->AddRectFilled(a, b, fade(IM_COL32(255, 255, 255, 28)));
        skewed_rect(list_, a, ImVec2(a.x + px(7), b.y), fade(IM_COL32_WHITE), fade(IM_COL32_WHITE));
    } else if (row_hovered_) {
        list_->AddRectFilled(hover_a_, hover_b_, fade(IM_COL32(255, 255, 255, 12)));
    }
    mark_shown_ = row_marked_;
    list_->PopClipRect();
    list_->ChannelsMerge();
}

// One more title, row or button of the page: it fades in and rises a little, 50 ms after the one above.
void Launcher::enter_item() {
    const float delay = 0.05f * static_cast<float>(std::min(item_count_++, 10));
    const float t = ease_out((static_cast<float>(ImGui::GetTime()) - page_since_ - 0.1f - delay) / 0.35f);
    origin_.y -= item_shift_;
    item_shift_ = px(14) * (1 - t);
    origin_.y += item_shift_;
    g_alpha = page_alpha_ * t;
}

// Keys acting on the whole launcher, after the frame's widgets.
void Launcher::after_frame(float now, float since) {
    // MC3_LAUNCHER_AUTOPLAY=<seconds>: test scripts press Play.
    static const float autoplay = [] {
        char value[16] = {};
        return GetEnvironmentVariableA("MC3_LAUNCHER_AUTOPLAY", value, sizeof(value)) ? static_cast<float>(std::atof(value)) : -1.0f;
    }();
    if (autoplay >= 0 && since >= autoplay && disc_) play_ = done_ = true;
    // Start on a controller plays from any page.
    if (!wizard_ && disc_ && rebinding_ < 0 && ImGui::IsKeyPressed(ImGuiKey_GamepadStart)) play_ = done_ = true;

    // Back: from the page to the menu, then to the first page; a step back in the guide.
    if (rebinding_ < 0 && cancel_frame_ != ImGui::GetFrameCount() &&
        (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight))) {
        if (wizard_) {
            if (wizard_step_ > 0) {
                --wizard_step_;
                page_since_ = now;
            }
        } else if (!menu_has_focus_) {
            back_to_menu();
        } else if (page_ != Page::kPlay) {
            page_ = Page::kPlay;
            menu_cursor_ = 0;
            page_since_ = now;
        } else {
            ask(Confirm::kQuit);
        }
    }
    leave_page_on_left();
}

// The page's widgets go back to ImGui's own navigation off, the menu on the left takes the keys again.
void Launcher::back_to_menu() {
    menu_has_focus_ = true;
    focus_panel_ = false;
    ImGui::SetNavID(0, ImGuiNavLayer_Main, 0, ImRect());
}

// Left on the page's leftmost widget (ImGui found nothing further left): back to the menu.
void Launcher::leave_page_on_left() {
    const ImGuiID nav_id = ImGui::GetCurrentContext()->NavId;
    if (left_pending_ && nav_id == left_from_) back_to_menu();
    left_pending_ = false;
    if (!menu_has_focus_ && !wizard_ && rebinding_ < 0 && !ImGui::IsAnyItemActive() &&
        value_moved_frame_ != ImGui::GetFrameCount() && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
        key_pressed({ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft})) {
        left_pending_ = true;
        left_from_ = nav_id;
    }
}

// The menu on the left: one item per page, the current one on a leaning red bar. Moving the mouse over an item opens
// its page; Quit and Launcher (asking first) and Resume (game) act when pressed. Keyboard and controller: up and down move through the
// items (and their pages), right enters the page, Enter or A acts or enters.
void Launcher::side_menu(float now, float since, const char* const* labels, const Page* targets, int count) {
    const auto action_only = [&](int i) { return targets[i] == Page::kQuit || targets[i] == Page::kLauncher; };
    const auto select = [&](int i) {
        menu_cursor_ = i;
        if (!action_only(i) && page_ != targets[i]) {
            page_ = targets[i];
            page_since_ = now;
        }
    };
    const auto act = [&](int i) {
        if (in_game_ && targets[i] == Page::kPlay) {
            resume();
        } else if (action_only(i)) {
            ask(targets[i] == Page::kQuit ? Confirm::kQuit : Confirm::kLauncher);
            back_to_menu();
        } else if (!in_game_ && targets[i] == Page::kPlay && disc_) {
            play_ = done_ = true;
        } else {
            menu_has_focus_ = false;  // into the page
            focus_panel_ = true;
        }
    };
    if (menu_cursor_ >= count || (!action_only(menu_cursor_) && targets[menu_cursor_] != page_)) {
        for (int i = 0; i < count; ++i) {
            if (targets[i] == page_) menu_cursor_ = i;
        }
    }
    if (menu_has_focus_ && rebinding_ < 0) {
        if (menu_key_pressed({ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp})) {
            select((menu_cursor_ + count - 1) % count);
        } else if (menu_key_pressed({ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown})) {
            select((menu_cursor_ + 1) % count);
        } else if (key_pressed({ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_GamepadFaceDown})) {
            act(menu_cursor_);
        } else if (key_pressed({ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight}) && !action_only(menu_cursor_)) {
            menu_has_focus_ = false;
            focus_panel_ = true;
            entered_page_frame_ = ImGui::GetFrameCount();
        }
    }
    // LB and RB (L1 and R1), Q and E: from Play to the previous and next page; the other pages have tabs, and there they change those.
    if (rebinding_ < 0 && page_ == Page::kPlay && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        const bool previous = key_pressed({ImGuiKey_GamepadL1, ImGuiKey_Q, ImGuiKey_PageUp});
        const bool next = key_pressed({ImGuiKey_GamepadR1, ImGuiKey_E, ImGuiKey_PageDown});
        if (previous || next) {
            if (!menu_has_focus_) back_to_menu();
            int i = menu_cursor_;
            do {
                i = (i + (next ? 1 : count - 1)) % count;
            } while (action_only(i));
            select(i);
        }
    }
    for (int i = 0; i < count; ++i) {
        g_alpha = ease_out((since - 0.25f - 0.07f * static_cast<float>(i)) / 0.7f);
        const float enter = (1 - g_alpha) * -px(60);
        // Three groups: play, the pages, leaving (with About in the launcher); a thin line between them.
        const bool group = i == 1 || i == count - 2;
        const ImVec2 a(px(86) + enter, px(240) + px(64) * static_cast<float>(i) + px(24) * static_cast<float>((i >= 1) + (i >= count - 2)));
        if (group) {
            const float y = a.y - px(17);
            const ImU32 line = fade(IM_COL32(255, 255, 255, 60)), clear = fade(IM_COL32(255, 255, 255, 0));
            list_->AddRectFilledMultiColor(ImVec2(a.x + px(22), y), ImVec2(a.x + px(260), y + std::max(1.0f, px(1.5f))), line, clear, clear, line);
        }
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(i);
        const bool pressed = ImGui::InvisibleButton("##menu", ImVec2(px(360), px(54)));  // the keys are handled above
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        const ImVec2 mouse = ImGui::GetIO().MouseDelta;
        if (hovered && mouse.x * mouse.x + mouse.y * mouse.y > 0 && hover_item_ != i) {  // the mouse arrived here
            hover_item_ = i;
            hover_since_ = now;
            hover_armed_ = true;
        }
        if (hovered && hover_armed_ && hover_item_ == i && now - hover_since_ > 0.12f) {  // and rested a moment
            hover_armed_ = false;
            select(i);
        }
        if (!hovered && hover_item_ == i) hover_item_ = -1;
        if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (pressed) {
            select(i);
            act(i);
        }
        // The current page's item, or Quit or Launcher while the cursor is on it.
        const bool current = action_only(menu_cursor_) ? menu_cursor_ == i : targets[i] == page_;
        const float on = anim(ImGui::GetID(labels[i]), current);
        const float shift = px(16) * on;
        const float bar = measure(black_, px(36), labels[i]).x + px(64);  // the label plus padding
        const ImVec2 b(a.x + bar * on + shift, a.y + px(54));
        if (on > 0.01f) {
            // Brighter while the keys move through the menu; darker once they work on the page.
            const float lit = anim(ImGui::GetID(labels[i]) + 1, menu_has_focus_ || wizard_);
            skewed_rect(list_, ImVec2(a.x + shift, a.y), b, mix(IM_COL32(70, 12, 16, 255), kRed, lit), mix(IM_COL32(50, 8, 12, 255), kRedDark, lit));
            skewed_rect(list_, ImVec2(a.x - px(14) + shift, a.y), ImVec2(a.x - px(6) + shift, b.y),
                        fade(IM_COL32_WHITE, on * (0.25f + 0.75f * lit)), fade(IM_COL32_WHITE, on * (0.25f + 0.75f * lit)));
            if (lit > 0.01f) list_->AddRectFilled(ImVec2(a.x + shift, b.y + px(3)), ImVec2(b.x, b.y + px(6)), fade(IM_COL32_WHITE, lit));
            // Like a car's lights: the bar trails off to the right, and a glint runs along it every 2.4 s.
            skewed_rect(list_, ImVec2(b.x, a.y), ImVec2(b.x + px(150) * on, b.y), fade(kRed, 0.5f * on), fade(kRed, 0));
            const float run = ease_out(std::fmod(now / 2.4f, 1.0f) / 0.6f), glint = px(70);
            const float x = a.x + shift - glint + (b.x + px(150) - a.x - shift + glint) * run;
            const ImU32 clear = fade(IM_COL32_WHITE, 0), light = fade(IM_COL32_WHITE, 0.4f * on * (1 - run));
            list_->PushClipRect(ImVec2(a.x + shift, a.y), ImVec2(b.x + px(150) * on, b.y), true);
            list_->AddRectFilledMultiColor(ImVec2(x - glint, a.y), ImVec2(x, b.y), clear, light, light, clear);
            list_->AddRectFilledMultiColor(ImVec2(x, a.y), ImVec2(x + glint, b.y), light, clear, clear, light);
            list_->PopClipRect();
        }
        text(black_, px(36), ImVec2(a.x + px(22) + shift, a.y + px(7)), mix(hovered ? kInk : kDim, IM_COL32_WHITE, on), labels[i]);
        if (targets[i] == Page::kAbout && update_available()) {  // a newer version: a dot after the label
            const ImVec2 dot(a.x + px(22) + shift + measure(black_, px(36), labels[i]).x + px(16), a.y + px(16));
            const float p = std::fmod(static_cast<float>(ImGui::GetTime()), 1.8f) / 1.8f;
            list_->AddCircleFilled(dot, px(6), fade(kAmber));
            list_->AddCircle(dot, px(6) + px(10) * p, fade(kAmber, 0.6f * (1 - p)), 0, px(2));
        }
    }
}

// Disc, controller and version on the left; the keys that select and go back on the right.
void Launcher::bottom_bar(float since) {
    const Texts& t = T();
    const ImVec2 screen(static_cast<float>(width_), static_cast<float>(height_));
    g_alpha = ease_out((since - 0.4f) / 0.6f);
    const float bar_y = screen.y - px(56);
    list_->AddRectFilled(ImVec2(0, bar_y), screen, fade(IM_COL32(4, 4, 5, 196)));
    list_->AddLine(ImVec2(0, bar_y), ImVec2(screen.x, bar_y), fade(IM_COL32(255, 255, 255, 18)));
    float x = px(86);
    const float text_y = bar_y + px(17);
    const auto field = [&](const char* label, const char* value) {
        text(body_, px(18), ImVec2(x, text_y), kDim, label);
        x += measure(body_, px(18), label).x + px(6);
        text(body_bold_, px(18), ImVec2(x, text_y), kInk, value);
        x += measure(body_bold_, px(18), value).x + px(28);
    };
    if (!in_game_) {  // first in the bar: the launcher's music on and off; the game's own volume stays in the settings
        const bool muted = setting("launcher_mute") != 0;
        const ImVec2 at(x - px(10), bar_y + px(12)), end(at.x + px(40), bar_y + px(44));
        const bool hover = !g_confirming && ImGui::IsMouseHoveringRect(at, end);
        if (hover) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            list_->AddRectFilled(at, end, fade(IM_COL32(255, 255, 255, 28)), px(16));
        }
        const ImU32 ink = fade(hover ? kInk : kDim);
        const float cx = at.x + px(10), cy = at.y + px(16), s = px(14);
        list_->AddRectFilled(ImVec2(cx, cy - s * 0.2f), ImVec2(cx + s * 0.3f, cy + s * 0.2f), ink);
        const ImVec2 cone[] = {ImVec2(cx + s * 0.3f, cy - s * 0.2f), ImVec2(cx + s * 0.7f, cy - s * 0.5f),
                               ImVec2(cx + s * 0.7f, cy + s * 0.5f), ImVec2(cx + s * 0.3f, cy + s * 0.2f)};
        list_->AddConvexPolyFilled(cone, 4, ink);
        if (muted) {
            list_->AddLine(ImVec2(cx + s * 0.95f, cy - s * 0.25f), ImVec2(cx + s * 1.45f, cy + s * 0.25f), ink, px(1.8f));
            list_->AddLine(ImVec2(cx + s * 0.95f, cy + s * 0.25f), ImVec2(cx + s * 1.45f, cy - s * 0.25f), ink, px(1.8f));
        } else {
            for (const float r : {0.45f, 0.8f}) {
                list_->PathArcTo(ImVec2(cx + s * 0.7f, cy), s * r, -0.9f, 0.9f);
                list_->PathStroke(ink, 0, px(1.6f));
            }
        }
        if (hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) set_setting("launcher_mute", muted ? 0.0f : 1.0f);
        x = end.x + px(20);
    }
    if (!in_game_) field(t.bar_disc, disc_ ? t.bar_disc_ok : t.bar_disc_none);
    field(t.bar_pad, pad_connected_ ? t.bar_pad_on : t.bar_pad_off);
    field(t.bar_version, MC3PORT_VERSION);
    // In sight on every page, in the in-game menu too: a newer version (to About, which installs it) and the report.
    // Over the bar, bottom left, apart from its fields: rounded buttons to the update, the report, the support, the music.
    float button_x = px(86);
    const float button_y = bar_y - px(52);
    struct BarButton {
        ImVec2 at;
        bool hover, clicked;
    };
    // Pills with a soft shadow that rise a little under the mouse: glass (`fill` 0) or solid in `fill`.
    const auto button = [&](float width, ImU32 fill) {
        BarButton b{ImVec2(button_x, button_y), false, false};
        b.hover = !g_confirming && ImGui::IsMouseHoveringRect(b.at, ImVec2(button_x + width, button_y + px(36)));
        if (b.hover) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            b.at.y -= px(2);
        }
        const ImVec2 end(b.at.x + width, b.at.y + px(36));
        list_->AddRectFilled(ImVec2(b.at.x, b.at.y + px(4)), ImVec2(end.x, end.y + px(4)), fade(IM_COL32(0, 0, 0, b.hover ? 120 : 80)), px(18));
        if (fill) {
            list_->AddRectFilled(b.at, end, fade(b.hover ? mix(fill, IM_COL32(255, 255, 255, 255), 0.15f) : fill), px(18));
            list_->AddRectFilled(ImVec2(b.at.x + px(10), b.at.y + px(1)), ImVec2(end.x - px(10), b.at.y + px(2)), fade(IM_COL32(255, 255, 255, 70)));
        } else {
            list_->AddRectFilled(b.at, end, fade(IM_COL32(18, 18, 22, 190)), px(18));
            list_->AddRectFilled(b.at, end, fade(IM_COL32(255, 255, 255, b.hover ? 40 : 20)), px(18));
            list_->AddRect(b.at, end, fade(IM_COL32(255, 255, 255, b.hover ? 70 : 36)), px(18), 0, px(1));
        }
        b.clicked = b.hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        button_x = end.x + px(10);
        return b;
    };
    enum { kNoIcon, kFlag, kMug };
    const auto link = [&](const char* label, ImU32 colour, int icon = kNoIcon, ImU32 fill = 0, bool pulse = false) {
        const ImVec2 size = measure(body_bold_, px(16), label);
        const float icon_width = icon == kNoIcon ? 0 : px(26);
        const BarButton b = button(size.x + px(36) + icon_width, fill);
        if (pulse) {  // a crash to report: an amber border and a ring that widens and fades, every 1.6 s
            const float width = size.x + px(36) + icon_width, p = std::fmod(static_cast<float>(ImGui::GetTime()), 1.6f) / 1.6f;
            const ImVec2 end(b.at.x + width, b.at.y + px(36));
            list_->AddRect(b.at, end, fade(colour), px(18), 0, px(1.5f));
            const float grow = px(10) * p;
            const ImU32 ring = (colour & 0x00FFFFFFu) | (static_cast<ImU32>(200 * (1 - p)) << 24);
            list_->AddRect(ImVec2(b.at.x - grow, b.at.y - grow), ImVec2(end.x + grow, end.y + grow), fade(ring), px(18) + grow, 0, px(2));
        }
        const ImU32 ink = fade(colour);
        const float s = px(16), ix = b.at.x + px(16), cy = b.at.y + px(18);
        if (icon == kFlag) {  // a flag on its pole
            list_->AddLine(ImVec2(ix + s * 0.12f, cy - s * 0.55f), ImVec2(ix + s * 0.12f, cy + s * 0.55f), ink, px(1.8f));
            const ImVec2 flag[] = {ImVec2(ix + s * 0.12f, cy - s * 0.55f), ImVec2(ix + s * 0.95f, cy - s * 0.45f),
                                   ImVec2(ix + s * 0.95f, cy + s * 0.05f), ImVec2(ix + s * 0.12f, cy - s * 0.05f)};
            list_->AddConvexPolyFilled(flag, 4, ink);
        } else if (icon == kMug) {  // Ko-fi's cup with its heart
            list_->AddRect(ImVec2(ix, cy - s * 0.42f), ImVec2(ix + s * 0.78f, cy + s * 0.45f), ink, s * 0.14f, 0, px(1.7f));
            list_->PathArcTo(ImVec2(ix + s * 0.8f, cy - s * 0.02f), s * 0.24f, -1.5708f, 1.5708f);
            list_->PathStroke(ink, 0, px(1.7f));
            const ImU32 heart = ink;
            const float hx = ix + s * 0.39f, hy = cy - s * 0.02f, r = s * 0.1f;
            list_->AddCircleFilled(ImVec2(hx - r * 0.95f, hy - r * 0.35f), r, heart);
            list_->AddCircleFilled(ImVec2(hx + r * 0.95f, hy - r * 0.35f), r, heart);
            list_->AddTriangleFilled(ImVec2(hx - r * 1.9f, hy - r * 0.05f), ImVec2(hx + r * 1.9f, hy - r * 0.05f),
                                     ImVec2(hx, hy + r * 1.9f), heart);
        }
        text(body_bold_, px(16), ImVec2(b.at.x + px(18) + icon_width, b.at.y + (px(36) - size.y) / 2), ink, label);
        return b.clicked;
    };
    if (update_available()) {
        std::string version;
        {
            std::lock_guard<std::mutex> lock(updates_.mutex);
            version = updates_.version;
        }
        char label[64];
        std::snprintf(label, sizeof(label), t.update_to, version.c_str());
        if (link(label, kAmber)) {
            page_ = Page::kAbout;
            page_since_ = static_cast<float>(ImGui::GetTime());
        }
    }
    if (crash_report_ready() ? link(t.crash_link, kAmber, kFlag, 0, true) : link(t.report, kInk, kFlag)) report_problem();
    if (link(t.support, IM_COL32(255, 255, 255, 255), kMug, IM_COL32(255, 94, 91, 255))) {  // Ko-fi's colour
        ShellExecuteA(nullptr, "open", "https://ko-fi.com/sicksartori", nullptr, nullptr, SW_SHOWNORMAL);
    }
    float right = screen.x - px(86);
    const bool pad = pad_connected_;
    const auto hint = [&](const char* key, ImU32 colour, const char* label) {
        const float label_width = measure(body_, px(18), label).x;
        right -= label_width;
        text(body_, px(18), ImVec2(right, text_y), kDim, label);
        if (pad) {  // the button's glyph
            const float key_width = pad_icon(list_, key, ImVec2(0, 0), px(22), false);
            right -= key_width + px(8);
            pad_icon(list_, key, ImVec2(right, text_y), px(22));
        } else {  // keycaps, one per key: "Q E" is two, the four arrows four
            const std::string keys = key;
            const bool arrows = keys.rfind("\xE2\x86", 0) == 0;
            std::vector<std::string> caps;
            for (size_t i = 0; i < keys.size();) {
                const size_t end = arrows ? i + 3 : std::min(keys.find(' ', i), keys.size());
                caps.push_back(keys.substr(i, end - i));
                i = arrows ? end : end + 1;
            }
            const float cap_h = px(24), gap = px(4), depth = px(3);
            float total = -gap;
            for (const std::string& cap : caps) total += std::max(cap_h, measure(body_bold_, px(14), cap.c_str()).x + px(12)) + gap;
            right -= total + px(8);
            float cap_x = right;
            const float top = text_y - px(2);
            for (const std::string& cap : caps) {
                const float w = std::max(cap_h, measure(body_bold_, px(14), cap.c_str()).x + px(12));
                list_->AddRectFilled(ImVec2(cap_x, top + depth), ImVec2(cap_x + w, top + cap_h), fade(mix(colour, IM_COL32(0, 0, 0, 255), 0.5f)), px(5));
                list_->AddRectFilled(ImVec2(cap_x, top), ImVec2(cap_x + w, top + cap_h - depth), fade(colour), px(5));
                const ImVec2 size = measure(body_bold_, px(14), cap.c_str());
                text(body_bold_, px(14), ImVec2(cap_x + (w - size.x) / 2, top + (cap_h - depth - size.y) / 2), IM_COL32(6, 6, 7, 255), cap.c_str());
                cap_x += w + gap;
            }
        }
        right -= px(24);
    };
    // Every key of this screen, read left to right: move, select, back, tabs or pages, play or resume (drawn from the
    // right). The controller's buttons when one is connected, else the keyboard's.
    if (in_game_) {
        hint(pad ? "Start" : "F1", kChrome, t.resume_hint);
    } else if (!wizard_ && disc_ && pad) {  // on the keyboard Enter is already there, to select
        hint("Start", kChrome, t.play_hint);
    }
    if (!wizard_) hint(pad ? "LB RB" : "Q E", kChrome, page_ == Page::kPlay ? t.pages_hint : t.tabs_hint);
    hint(pad ? "B" : "Esc", IM_COL32(255, 90, 90, 255), t.back);
    hint(pad ? "A" : in_language("Enter", "Invio", "Enter", "Intro"), kGreen, t.select);
    hint(pad ? t.dpad : "\xE2\x86\x91\xE2\x86\x93\xE2\x86\x90\xE2\x86\x92", kChrome,
         pad && menu_has_focus_ && !wizard_ ? t.enter_hint : t.move_hint);
}

// --- in game ---

// Whether the keys and buttons that close the menu are let go: otherwise the resumed game would see them (Start
// would open its own pause menu, Enter or A would choose something).
bool closing_inputs_released(decltype(&XInputGetState) get_state) {
    for (const int key : {VK_ESCAPE, VK_RETURN, VK_SPACE, VK_F1, VK_BACK, VK_LBUTTON}) {
        if (key_down(key)) return false;
    }
    XINPUT_STATE state;
    for (DWORD i = 0; get_state && i < 4; ++i) {
        if (get_state(i, &state) == ERROR_SUCCESS &&
            (state.Gamepad.wButtons || state.Gamepad.bLeftTrigger > 30 || state.Gamepad.bRightTrigger > 30)) {
            return false;
        }
    }
    return true;
}

// The controllers into ImGui, like its Win32 backend but for every port (the backend reads only the first, and only
// learns of a controller plugged in later from a window message the game window does not pass on): their buttons
// together. The left stick also works as a d-pad, so it moves through menus and pages, with hysteresis so a
// direction holds until the stick comes well back.
void Launcher::poll_gamepads(float now) {
    ImGuiIO& io = ImGui::GetIO();
    const bool rescan = now - pad_rescan_ > 0.5f;  // XInputGetState on an empty port is slow
    if (rescan) pad_rescan_ = now;
    XINPUT_GAMEPAD pad{};
    bool any = false;
    for (DWORD i = 0; xinput_get_state_ && i < 4; ++i) {
        if (!pad_present_[i] && !rescan) continue;
        XINPUT_STATE state{};
        pad_present_[i] = xinput_get_state_(i, &state) == ERROR_SUCCESS;
        if (!pad_present_[i]) continue;
        any = true;
        const XINPUT_GAMEPAD& g = state.Gamepad;
        pad.wButtons |= g.wButtons;
        pad.bLeftTrigger = std::max(pad.bLeftTrigger, g.bLeftTrigger);
        pad.bRightTrigger = std::max(pad.bRightTrigger, g.bRightTrigger);
        const auto larger = [](SHORT a, SHORT b) { return std::abs(static_cast<int>(a)) >= std::abs(static_cast<int>(b)) ? a : b; };
        pad.sThumbLX = larger(pad.sThumbLX, g.sThumbLX);
        pad.sThumbLY = larger(pad.sThumbLY, g.sThumbLY);
        pad.sThumbRX = larger(pad.sThumbRX, g.sThumbRX);
        pad.sThumbRY = larger(pad.sThumbRY, g.sThumbRY);
    }
    pad_connected_ = any;
    if (!any) {
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;  // ImGui then clears the gamepad keys
        stick_x_ = stick_y_ = 0;
        return;
    }
    // The Back and Start that opened the menu are still down for a while: the menu must not see them as new presses.
    constexpr WORD kOpening = XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK;
    if (opening_buttons_held_) {
        if (pad.wButtons & kOpening) pad.wButtons &= ~kOpening;
        else opening_buttons_held_ = false;
    }
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    const auto axis = [](SHORT value, int& direction) {
        const float v = static_cast<float>(value) / 32767.0f;
        if (direction == 0 && v > 0.55f) direction = 1;
        else if (direction == 0 && v < -0.55f) direction = -1;
        else if (direction != 0 && std::fabs(v) < 0.35f) direction = 0;
    };
    const int was_x = stick_x_, was_y = stick_y_;
    axis(pad.sThumbLX, stick_x_);
    axis(pad.sThumbLY, stick_y_);
    // The stick presses the d-pad in pulses at a menu's pace: once when it tilts, then after kStickDelay every
    // kStickRate while it stays tilted. Held down for real, ImGui would repeat 20 times a second.
    constexpr float kStickDelay = 0.4f, kStickRate = 0.15f;
    bool pulse = false;
    if (stick_x_ != was_x || stick_y_ != was_y) {
        pulse = stick_x_ != 0 || stick_y_ != 0;
        stick_repeat_at_ = now + kStickDelay;
    } else if ((stick_x_ != 0 || stick_y_ != 0) && now >= stick_repeat_at_) {
        pulse = true;
        stick_repeat_at_ = now + kStickRate;
    }
    const auto button = [&](ImGuiKey key, WORD mask, bool also = false) { io.AddKeyEvent(key, (pad.wButtons & mask) != 0 || also); };
    const auto analog = [&](ImGuiKey key, int value, int v0, int v1) {
        const float v = std::clamp(static_cast<float>(value - v0) / static_cast<float>(v1 - v0), 0.0f, 1.0f);
        io.AddKeyAnalogEvent(key, v > 0.10f, v);
    };
    button(ImGuiKey_GamepadStart, XINPUT_GAMEPAD_START);
    button(ImGuiKey_GamepadBack, XINPUT_GAMEPAD_BACK);
    button(ImGuiKey_GamepadFaceLeft, XINPUT_GAMEPAD_X);
    button(ImGuiKey_GamepadFaceRight, XINPUT_GAMEPAD_B);
    button(ImGuiKey_GamepadFaceUp, XINPUT_GAMEPAD_Y);
    button(ImGuiKey_GamepadFaceDown, XINPUT_GAMEPAD_A);
    button(ImGuiKey_GamepadDpadLeft, XINPUT_GAMEPAD_DPAD_LEFT, pulse && stick_x_ < 0);
    button(ImGuiKey_GamepadDpadRight, XINPUT_GAMEPAD_DPAD_RIGHT, pulse && stick_x_ > 0);
    button(ImGuiKey_GamepadDpadUp, XINPUT_GAMEPAD_DPAD_UP, pulse && stick_y_ > 0);
    button(ImGuiKey_GamepadDpadDown, XINPUT_GAMEPAD_DPAD_DOWN, pulse && stick_y_ < 0);
    button(ImGuiKey_GamepadL1, XINPUT_GAMEPAD_LEFT_SHOULDER);
    button(ImGuiKey_GamepadR1, XINPUT_GAMEPAD_RIGHT_SHOULDER);
    button(ImGuiKey_GamepadL3, XINPUT_GAMEPAD_LEFT_THUMB);
    button(ImGuiKey_GamepadR3, XINPUT_GAMEPAD_RIGHT_THUMB);
    analog(ImGuiKey_GamepadL2, pad.bLeftTrigger, XINPUT_GAMEPAD_TRIGGER_THRESHOLD, 255);
    analog(ImGuiKey_GamepadR2, pad.bRightTrigger, XINPUT_GAMEPAD_TRIGGER_THRESHOLD, 255);
    constexpr int kDead = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
    analog(ImGuiKey_GamepadLStickLeft, pad.sThumbLX, -kDead, -32768);
    analog(ImGuiKey_GamepadLStickRight, pad.sThumbLX, kDead, 32767);
    analog(ImGuiKey_GamepadLStickUp, pad.sThumbLY, kDead, 32767);
    analog(ImGuiKey_GamepadLStickDown, pad.sThumbLY, -kDead, -32768);
    analog(ImGuiKey_GamepadRStickLeft, pad.sThumbRX, -kDead, -32768);
    analog(ImGuiKey_GamepadRStickRight, pad.sThumbRX, kDead, 32767);
    analog(ImGuiKey_GamepadRStickUp, pad.sThumbRY, kDead, 32767);
    analog(ImGuiKey_GamepadRStickDown, pad.sThumbRY, -kDead, -32768);
}

// Only while keys or a controller move through the page: ImGui keeps the focus while the menu on the left has them, and
// after a click, and two selections at once say neither.
bool Launcher::nav_selected() const {
    return ImGui::IsItemFocused() && (!menu_has_focus_ || wizard_) && ImGui::GetCurrentContext()->NavCursorVisible;
}

void Launcher::focus_frame(ImVec2 a, ImVec2 b, bool hover) {
    if (hover && !g_confirming && ImGui::IsMouseHoveringRect(a, b) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
        row_hovered_ = true;
        hover_a_ = a;
        hover_b_ = b;
    }
    if (!nav_selected()) return;
    row_marked_ = true;
    row_a_ = a;
    row_b_ = b;
}

int Launcher::value_step() {
    if (!nav_selected() || rebinding_ >= 0 || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) return 0;
    if (ImGui::GetFrameCount() == entered_page_frame_) return 0;  // the Right that came into the page, not a change
    const auto held = [](ImGuiKey key) { return ImGui::IsKeyDown(key); };
    const bool left = held(ImGuiKey_LeftArrow) || held(ImGuiKey_GamepadDpadLeft);
    if (!left && !held(ImGuiKey_RightArrow) && !held(ImGuiKey_GamepadDpadRight)) return 0;
    ImGui::NavMoveRequestCancel();  // the arrows belong to the value, not to the next widget
    // Held at the far end, left stays on the row: only a new press leaves the page.
    if (left && !ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) && !ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false)) {
        value_moved_frame_ = ImGui::GetFrameCount();
    }
    if (menu_key_pressed({ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft})) return -1;
    if (menu_key_pressed({ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight})) return 1;
    return 0;
}

bool Launcher::step_slider(float* value, float minimum, float maximum) {
    if (ImGui::IsItemActive()) return false;  // A took it: ImGui's own keys move it
    const int step = value_step();
    if (!step) return false;
    const float next = std::clamp(*value + static_cast<float>(step) * (maximum - minimum) / 20.0f, minimum, maximum);
    if (next == *value) return false;
    *value = next;
    value_moved_frame_ = ImGui::GetFrameCount();
    return true;
}

// A thin red frame around the last ImGui widget while it is hovered, like the launcher's own buttons, and the row's mark
// while it is selected; ImGui's own navigation rectangle is off.
void Launcher::focus_ring() {
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_NoNavOverride);  // the mouse, not the selection
    const float hot = anim(ImGui::GetItemID(), hovered);
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    if (hot >= 0.01f) list_->AddRect(ImVec2(a.x - px(2), a.y - px(2)), ImVec2(b.x + px(2), b.y + px(2)), fade(kRed, hot), 0, 0, px(1.5f));
    focus_frame(a, b);
}

// Xbox-style glyphs for the controller's buttons, drawn with circles and rounded boxes (no textures): the face
// buttons in their colours, bumpers and triggers, the sticks with their direction, the d-pad, Start and Back. The
// names are the bindings' and the hints' ("A", "LB", "RT", "L ←", "D-pad ↑", "Start", "Back", "Black",
// "White", "LB RB"). Returns the width used; with `draw` false it only measures.
float Launcher::pad_icon(ImDrawList* list, const char* name, ImVec2 at, float h, bool draw) {
    const std::string n = name;
    const float cy = at.y + h / 2;
    const ImU32 ink = fade(IM_COL32(6, 6, 7, 255)), chrome = fade(kChrome);
    const auto label = [&](const char* str, float cx, float size, ImU32 colour) {
        if (!draw) return;
        const ImVec2 s = measure(body_bold_, size, str);
        list->AddText(body_bold_, size, ImVec2(cx - s.x / 2, cy - s.y / 2), colour, str);
    };
    const auto circle = [&](const char* letter, ImU32 colour) {
        if (draw) list->AddCircleFilled(ImVec2(at.x + h / 2, cy), h / 2, fade(colour));
        label(letter, at.x + h / 2, h * 0.62f, ink);
        return h;
    };
    const auto bumper = [&](const char* str, float x) {  // wide and low, rounder on top
        const float w = h * 1.7f, top = cy - h * 0.34f, bottom = cy + h * 0.34f;
        if (draw) {
            list->AddRectFilled(ImVec2(x, top), ImVec2(x + w, cy + h * 0.1f), chrome, h * 0.32f, ImDrawFlags_RoundCornersTop);
            list->AddRectFilled(ImVec2(x, cy - h * 0.05f), ImVec2(x + w, bottom), chrome, h * 0.1f, ImDrawFlags_RoundCornersBottom);
        }
        label(str, x + w / 2, h * 0.5f, ink);
        return w;
    };
    const auto trigger = [&](const char* str) {  // tall, rounder on top
        const float w = h * 1.05f;
        if (draw) {
            list->AddRectFilled(ImVec2(at.x, at.y), ImVec2(at.x + w, cy + h * 0.1f), chrome, h * 0.42f, ImDrawFlags_RoundCornersTop);
            list->AddRectFilled(ImVec2(at.x, cy - h * 0.1f), ImVec2(at.x + w, at.y + h), chrome, h * 0.14f, ImDrawFlags_RoundCornersBottom);
        }
        label(str, at.x + w / 2, h * 0.5f, ink);
        return w;
    };
    // The direction at the end of the name: an arrow in UTF-8.
    ImVec2 direction(0, 0);
    if (n.size() >= 3) {
        const std::string arrow = n.substr(n.size() - 3);
        if (arrow == "\xE2\x86\x91") direction = ImVec2(0, -1);
        else if (arrow == "\xE2\x86\x93") direction = ImVec2(0, 1);
        else if (arrow == "\xE2\x86\x90") direction = ImVec2(-1, 0);
        else if (arrow == "\xE2\x86\x92") direction = ImVec2(1, 0);
    }
    if (playstation_pad()) {  // the same buttons with PlayStation's symbols and names; the bindings keep Xbox's
        const auto face = [&](int shape, ImU32 colour) {  // the cross, circle, square and triangle on a chrome disc
            if (!draw) return h;
            const ImVec2 c(at.x + h / 2, cy);
            const float r = h * 0.22f, width = h * 0.085f;
            const ImU32 symbol = fade(colour);
            list->AddCircleFilled(c, h / 2, chrome);
            if (shape == 0) {
                list->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), symbol, width);
                list->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), symbol, width);
            } else if (shape == 1) {
                list->AddCircle(c, r * 1.05f, symbol, 0, width);
            } else if (shape == 2) {
                list->AddRect(ImVec2(c.x - r * 0.9f, c.y - r * 0.9f), ImVec2(c.x + r * 0.9f, c.y + r * 0.9f), symbol, 0, 0, width);
            } else {
                list->AddTriangle(ImVec2(c.x, c.y - r * 1.1f), ImVec2(c.x + r * 1.1f, c.y + r * 0.8f),
                                  ImVec2(c.x - r * 1.1f, c.y + r * 0.8f), symbol, width);
            }
            return h;
        };
        if (n == "A") return face(0, IM_COL32(45, 110, 220, 255));
        if (n == "B") return face(1, IM_COL32(220, 45, 60, 255));
        if (n == "X") return face(2, IM_COL32(200, 70, 170, 255));
        if (n == "Y") return face(3, IM_COL32(0, 160, 120, 255));
        if (n == "LB" || n == "White") return bumper("L1", at.x);
        if (n == "RB" || n == "Black") return bumper("R1", at.x);
        if (n == "LB RB") {
            const float w = bumper("L1", at.x);
            return w + h * 0.25f + bumper("R1", at.x + w + h * 0.25f);
        }
        if (n == "LT" || n == "RT") return trigger(playstation_name(n));
        if (n == "Back") name = playstation_name(n);  // drawn as a named pill below; Start's three lines are Options'
    }
    if (n == "A") return circle("A", kGreen);
    if (n == "B") return circle("B", IM_COL32(255, 90, 90, 255));
    if (n == "X") return circle("X", IM_COL32(90, 150, 255, 255));
    if (n == "Y") return circle("Y", IM_COL32(255, 210, 60, 255));
    if (n == "LB" || n == "White") return bumper("LB", at.x);
    if (n == "RB" || n == "Black") return bumper("RB", at.x);
    if (n == "LB RB") {
        const float w = bumper("LB", at.x);
        return w + h * 0.25f + bumper("RB", at.x + w + h * 0.25f);
    }
    if (n == "LT" || n == "RT") return trigger(name);
    if (n == "Start" || (n == "Back" && name == n)) {
        if (draw) {
            const ImVec2 c(at.x + h / 2, cy);
            list->AddCircleFilled(c, h / 2, chrome);
            if (n == "Start") {  // three lines
                for (int i = -1; i <= 1; ++i) {
                    list->AddLine(ImVec2(c.x - h * 0.24f, c.y + h * 0.19f * static_cast<float>(i)),
                                  ImVec2(c.x + h * 0.24f, c.y + h * 0.19f * static_cast<float>(i)), ink, h * 0.09f);
                }
            } else {  // two overlapping squares
                list->AddRect(ImVec2(c.x - h * 0.26f, c.y - h * 0.08f), ImVec2(c.x + h * 0.06f, c.y + h * 0.26f), ink, 0, 0, h * 0.08f);
                list->AddRect(ImVec2(c.x - h * 0.06f, c.y - h * 0.26f), ImVec2(c.x + h * 0.26f, c.y + h * 0.08f), ink, 0, 0, h * 0.08f);
            }
        }
        return h;
    }
    if (n.rfind("D-pad", 0) == 0 || n.rfind("Croce", 0) == 0) {  // a cross, the pressed arm in red
        if (draw) {
            const ImVec2 c(at.x + h / 2, cy);
            const float arm = h * 0.17f, reach = h * 0.5f;
            list->AddRectFilled(ImVec2(c.x - arm, c.y - reach), ImVec2(c.x + arm, c.y + reach), chrome, arm * 0.6f);
            list->AddRectFilled(ImVec2(c.x - reach, c.y - arm), ImVec2(c.x + reach, c.y + arm), chrome, arm * 0.6f);
            if (direction.x != 0 || direction.y != 0) {
                const ImVec2 tip(c.x + direction.x * reach, c.y + direction.y * reach);
                const ImVec2 lo(std::min(c.x, tip.x) - (direction.y != 0 ? arm : 0), std::min(c.y, tip.y) - (direction.x != 0 ? arm : 0));
                const ImVec2 hi(std::max(c.x, tip.x) + (direction.y != 0 ? arm : 0), std::max(c.y, tip.y) + (direction.x != 0 ? arm : 0));
                list->AddRectFilled(lo, hi, fade(kRed), arm * 0.6f);
            }
        }
        return h;
    }
    if (n == "LS" || n == "RS") {  // a stick pressed: ring, centre and letter
        const char letter[2] = {n[0], 0};
        const float letter_size = h * 0.55f;
        const ImVec2 s = measure(body_bold_, letter_size, letter);
        if (draw) {
            const ImVec2 c(at.x + h / 2, cy);
            list->AddCircle(c, h * 0.46f, chrome, 0, h * 0.09f);
            list->AddCircleFilled(c, h * 0.22f, chrome);
            list->AddCircle(c, h * 0.3f, chrome, 0, h * 0.05f);
            list->AddText(body_bold_, letter_size, ImVec2(at.x + h + h * 0.12f, cy - s.y / 2), fade(kInk), letter);
        }
        return h + h * 0.12f + s.x;
    }
    if (n.rfind("L ", 0) == 0 || n.rfind("R ", 0) == 0) {  // a stick tilted in its direction, with its letter
        const char letter[2] = {n[0], 0};
        const float letter_size = h * 0.55f;
        const ImVec2 s = measure(body_bold_, letter_size, letter);
        if (draw) {
            const ImVec2 c(at.x + h / 2, cy);
            list->AddCircle(c, h * 0.46f, chrome, 0, h * 0.09f);
            list->AddCircleFilled(ImVec2(c.x + direction.x * h * 0.17f, c.y + direction.y * h * 0.17f), h * 0.22f, chrome);
            list->AddText(body_bold_, letter_size, ImVec2(at.x + h + h * 0.12f, cy - s.y / 2), fade(kInk), letter);
        }
        return h + h * 0.12f + s.x;
    }
    // Anything else: the name in a chrome pill.
    const ImVec2 s = measure(body_bold_, h * 0.62f, name);
    const float w = std::max(h * 1.1f, s.x + h * 0.5f);
    if (draw) list->AddRectFilled(at, ImVec2(at.x + w, at.y + h), chrome, h / 2);
    label(name, at.x + w / 2, h * 0.62f, ink);
    return w;
}

void Launcher::resume() {
    if (resuming_) return;
    resuming_ = true;
    resume_since_ = now_;
}

// The game stops while the menu is open; so do the controllers' motors.
void Launcher::stop_rumble() {
    if (!xinput_set_state_) return;
    XINPUT_VIBRATION still{};
    for (DWORD i = 0; i < 4; ++i) xinput_set_state_(i, &still);
}

void Launcher::page_paused() {
    const Texts& t = T();
    title(t.paused);
    lead(t.paused_lead);
    if (GetModuleHandleW(L"RTSSHooks.dll")) status(false, t.rtss_heading, t.rtss_sub, nullptr, nullptr);
    status(pad_connected_, pad_connected_ ? t.pad_on : t.pad_off, pad_connected_ ? t.pad_on_sub : t.pad_off_sub, nullptr, nullptr);
    style_summary();
    if (restart_pending() && status(false, t.restart_needed, t.restart_lead, t.restart_now, "##restart", true)) {
        restart_game();
    }
    ImGui::SetCursorScreenPos(ImVec2(origin_.x, origin_.y + cursor_));
    if (big_button(t.back_to_game, "##resume", false)) resume();
}

// --- your music: playlists made in the launcher (soundtracks.cpp writes them as the Xbox dashboard did) ---

namespace {

std::string duration(uint64_t milliseconds) {
    const unsigned seconds = static_cast<unsigned>(milliseconds / 1000);
    char text[32];
    if (seconds >= 3600) {
        std::snprintf(text, sizeof(text), "%u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
    } else {
        std::snprintf(text, sizeof(text), "%u:%02u", seconds / 60, seconds % 60);
    }
    return text;
}

std::string playlist_detail(const MusicPlaylist& playlist) {
    uint64_t total = 0;
    for (const MusicSong& song : playlist.songs) total += song.milliseconds;
    char text[96];
    std::snprintf(text, sizeof(text), T().music_songs, playlist.songs.size(), duration(total).c_str());
    return text;
}

}  // namespace

// How many rows of `row` fit under the cursor, leaving `below` for what follows them; at least 3.
int Launcher::rows_fit(float row, float below) const {
    const float room = static_cast<float>(height_) - px(48) - below - (origin_.y + cursor_);
    return std::max(3, static_cast<int>(room / row));
}

float Launcher::button_width(const char* label) const { return measure(body_bold_, px(18), label).x + px(28); }

// Delete, then Sure? for 4 s: true on the second press.
bool Launcher::delete_button(const std::string& what, ImVec2 at, const char* id) {
    const Texts& t = T();
    const bool armed = music_confirm_ == what && ImGui::GetTime() - music_confirm_time_ < 4;
    if (!small_button(armed ? t.music_sure : t.music_delete, at, id)) return false;
    if (armed) {
        music_confirm_.clear();
        return true;
    }
    music_confirm_ = what;
    music_confirm_time_ = ImGui::GetTime();
    return false;
}

// The field a name is typed in: the new name on Enter, nothing on Escape (which then does nothing else).
std::optional<std::wstring> Launcher::name_field(const char* id, ImVec2 at, float width) {
    ImGui::SetCursorScreenPos(at);
    ImGui::PushItemWidth(width);
    ImGui::PushFont(body_bold_, px(18));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(8), px(5)));
    if (music_name_focus_) {
        ImGui::SetKeyboardFocusHere();
        music_name_focus_ = false;
    }
    const bool entered =
        ImGui::InputText(id, music_name_, sizeof(music_name_), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    focus_ring();
    if (ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        music_renaming_ = kNotRenaming;
        cancel_frame_ = ImGui::GetFrameCount();
    }
    ImGui::PopStyleVar();
    ImGui::PopFont();
    ImGui::PopItemWidth();
    return entered ? take_name() : std::nullopt;
}

// The typed name, without spaces around it and at most as long as the database keeps; none when empty.
std::optional<std::wstring> Launcher::take_name() {
    std::wstring name = wide(music_name_);
    while (!name.empty() && iswspace(name.back())) name.pop_back();
    while (!name.empty() && iswspace(name.front())) name.erase(name.begin());
    music_renaming_ = kNotRenaming;
    if (name.empty()) return std::nullopt;
    return name.substr(0, kSoundtrackNameLength);
}

void Launcher::start_renaming(int what, const std::wstring& name) {
    music_renaming_ = what;
    music_name_focus_ = true;
    std::snprintf(music_name_, sizeof(music_name_), "%s", utf8(name).c_str());
}

// Previous, the page, Next: shown when there is more than one page; both ends wrap around.
void Launcher::music_pager(int& page, int pages) {
    if (pages <= 1) return;
    const Texts& t = T();
    const float y = origin_.y + cursor_ + px(6);
    ImVec2 size;
    if (small_button(t.music_previous, ImVec2(origin_.x, y), "##music_previous", &size)) page = (page + pages - 1) % pages;
    char label[48];
    std::snprintf(label, sizeof(label), t.music_page, page + 1, pages);
    const ImVec2 label_size = measure(body_, px(17), label);
    text(body_, px(17), ImVec2(origin_.x + (panel_width_ - label_size.x) / 2, y + (size.y - label_size.y) / 2), kDim, label);
    if (small_button(t.music_next, ImVec2(origin_.x + panel_width_ - button_width(t.music_next), y), "##music_next")) {
        page = (page + 1) % pages;
    }
    cursor_ += size.y + px(16);
}

// The playlists: New playlist and Import folder, then each with its songs and length, to open.
void Launcher::music_list(const std::vector<MusicPlaylist>& playlists) {
    const Texts& t = T();
    lead(t.music_lead);
    const float y = origin_.y + cursor_;
    ImVec2 size;
    if (small_button(t.music_new, ImVec2(origin_.x, y), "##music_new", &size)) music_dialog_ = MusicDialog::kNewPlaylist;
    if (small_button(t.music_import, ImVec2(origin_.x + size.x + px(12), y), "##music_import")) {
        music_dialog_ = MusicDialog::kFolder;
    }
    cursor_ += size.y + px(20);
    if (playlists.empty()) {
        lead(t.music_none);
        return;
    }
    const int count = static_cast<int>(playlists.size()), per_page = rows_fit(px(74), px(60));
    const int pages = (count + per_page - 1) / per_page;
    music_list_page_ = std::min(music_list_page_, pages - 1);
    for (int i = music_list_page_ * per_page; i < std::min(count, (music_list_page_ + 1) * per_page); ++i) {
        char id[32];
        std::snprintf(id, sizeof(id), "##playlist%d", i);
        if (status(true, utf8(playlists[i].name).c_str(), playlist_detail(playlists[i]).c_str(), t.music_open, id)) {
            music_open_ = i;
            music_song_page_ = 0;
            music_renaming_ = kNotRenaming;
            focus_panel_ = true;
        }
    }
    music_pager(music_list_page_, pages);
}

// One playlist: its name (renamed in place), Back, Add songs, Rename, Delete, then its songs, each renamed or deleted.
MusicChange Launcher::music_playlist(const MusicPlaylist& playlist, size_t index) {
    const Texts& t = T();
    MusicChange change;
    float y = origin_.y + cursor_;
    if (music_renaming_ == kRenamingPlaylist) {
        if (const auto name = name_field("##playlist_name", ImVec2(origin_.x, y), panel_width_)) {
            change = [index, name = *name](std::vector<MusicPlaylist>& playlists) {
                if (index < playlists.size()) playlists[index].name = name;
                return std::string();
            };
        }
    } else {
        list_->PushClipRect(ImVec2(origin_.x, y), ImVec2(origin_.x + panel_width_, y + px(40)), true);
        text(body_bold_, px(28), ImVec2(origin_.x, y), kInk, utf8(playlist.name).c_str());
        list_->PopClipRect();
    }
    text(body_, px(17), ImVec2(origin_.x, y + px(40)), kDim, playlist_detail(playlist).c_str());
    cursor_ += px(72);

    y = origin_.y + cursor_;
    float x = origin_.x;
    ImVec2 size;
    if (small_button(t.music_back, ImVec2(x, y), "##music_back", &size)) {
        music_open_ = -1;
        music_renaming_ = kNotRenaming;
        focus_panel_ = true;
    }
    x += size.x + px(12);
    if (small_button(t.music_add, ImVec2(x, y), "##music_add", &size)) {
        music_dialog_ = MusicDialog::kAddSongs;
        music_dialog_index_ = index;
    }
    x += size.x + px(12);
    const bool renaming = music_renaming_ == kRenamingPlaylist;
    if (small_button(renaming ? t.music_ok : t.music_rename, ImVec2(x, y), "##music_rename", &size)) {
        if (!renaming) {
            start_renaming(kRenamingPlaylist, playlist.name);
        } else if (const auto name = take_name()) {
            change = [index, name = *name](std::vector<MusicPlaylist>& playlists) {
                if (index < playlists.size()) playlists[index].name = name;
                return std::string();
            };
        }
    }
    x += size.x + px(12);
    if (delete_button("playlist", ImVec2(x, y), "##music_delete")) {
        music_open_ = -1;
        focus_panel_ = true;
        change = [index](std::vector<MusicPlaylist>& playlists) {
            if (index < playlists.size()) playlists.erase(playlists.begin() + static_cast<std::ptrdiff_t>(index));
            return std::string();
        };
    }
    cursor_ += size.y + px(18);

    // The songs: number, name, length, Rename, Delete.
    const float row = px(46);
    const int count = static_cast<int>(playlist.songs.size()), per_page = rows_fit(row, px(60));
    const int pages = (count + per_page - 1) / per_page;
    music_song_page_ = std::min(music_song_page_, std::max(0, pages - 1));
    for (int s = music_song_page_ * per_page; s < std::min(count, (music_song_page_ + 1) * per_page); ++s) {
        const MusicSong& song = playlist.songs[s];
        y = origin_.y + cursor_;
        const bool this_one = music_renaming_ == s;
        const std::string what = "song" + std::to_string(s);
        const bool armed = music_confirm_ == what && ImGui::GetTime() - music_confirm_time_ < 4;
        const float delete_x = origin_.x + panel_width_ - button_width(armed ? t.music_sure : t.music_delete);
        const float rename_x = delete_x - px(8) - button_width(this_one ? t.music_ok : t.music_rename);
        const std::string length = duration(song.milliseconds);
        const float length_x = rename_x - px(14) - measure(body_, px(17), length.c_str()).x;
        char number[8], id[32];
        std::snprintf(number, sizeof(number), "%02d", s + 1);
        text(body_bold_, px(16), ImVec2(origin_.x, y + px(12)), kDim, number);
        const float name_x = origin_.x + px(36);
        if (this_one) {
            if (const auto name = name_field("##song_name", ImVec2(name_x, y + px(4)), length_x - px(12) - name_x)) {
                change = [index, s, name = *name](std::vector<MusicPlaylist>& playlists) {
                    if (index < playlists.size() && static_cast<size_t>(s) < playlists[index].songs.size()) {
                        playlists[index].songs[s].name = name;
                    }
                    return std::string();
                };
            }
        } else {
            list_->PushClipRect(ImVec2(name_x, y), ImVec2(length_x - px(12), y + row), true);
            text(body_, px(19), ImVec2(name_x, y + px(10)), kInk, utf8(song.name).c_str());
            list_->PopClipRect();
        }
        text(body_, px(17), ImVec2(length_x, y + px(12)), kDim, length.c_str());
        std::snprintf(id, sizeof(id), "##song_rename%d", s);
        if (small_button(this_one ? t.music_ok : t.music_rename, ImVec2(rename_x, y + px(5)), id)) {
            if (!this_one) {
                start_renaming(s, song.name);
            } else if (const auto name = take_name()) {
                change = [index, s, name = *name](std::vector<MusicPlaylist>& playlists) {
                    if (index < playlists.size() && static_cast<size_t>(s) < playlists[index].songs.size()) {
                        playlists[index].songs[s].name = name;
                    }
                    return std::string();
                };
            }
        }
        std::snprintf(id, sizeof(id), "##song_delete%d", s);
        if (delete_button(what, ImVec2(delete_x, y + px(5)), id)) {
            if (count == 1) music_open_ = -1;  // its last song: the playlist goes too
            change = [index, s](std::vector<MusicPlaylist>& playlists) {
                if (index < playlists.size() && static_cast<size_t>(s) < playlists[index].songs.size()) {
                    playlists[index].songs.erase(playlists[index].songs.begin() + s);
                }
                return std::string();
            };
        }
        cursor_ += row;
        list_->AddLine(ImVec2(origin_.x, origin_.y + cursor_ - px(2)), ImVec2(origin_.x + panel_width_, origin_.y + cursor_ - px(2)),
                       fade(IM_COL32(255, 255, 255, 16)));
    }
    cursor_ += px(8);
    music_pager(music_song_page_, pages);
    return change;
}

// Your music, a page of the launcher's menu (not in the game: the game reads the playlists when free roam starts). The
// list of playlists, or the one opened; every change is saved at once (change_music).
void Launcher::page_music() {
    const Texts& t = T();
    title(t.menu_music);
    const char* music_tabs[] = {t.custom_radio, t.ps2_loading_music};
    if (!ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
        key_pressed({ImGuiKey_GamepadL1, ImGuiKey_GamepadR1, ImGuiKey_Q, ImGuiKey_E, ImGuiKey_PageUp, ImGuiKey_PageDown})) {
        music_section_ = 1 - music_section_;
        if (!menu_has_focus_) focus_panel_ = true;
    }
    ImGui::PushID("music_main_tabs");
    tabs(music_tabs, 2, &music_section_);
    ImGui::PopID();
    if (music_section_ == 1) { page_loading_music(); return; }
    loading_cache_valid_ = false;
    preview_.stop();
    std::unique_lock<std::mutex> lock(g_music.mutex);
    if (!g_music.loaded && !g_music.running) {
        g_music.playlists = load_music(music_folder());
        g_music.loaded = true;
    }
    char detail[512];
    if (g_music.running) {
        lead(t.music_lead);
        if (g_music.saving || !g_music.total) {
            std::snprintf(detail, sizeof(detail), "%s", t.music_saving);
        } else {
            std::snprintf(detail, sizeof(detail), t.music_building, std::min(g_music.done + 1, g_music.total), g_music.total,
                          g_music.file.c_str());
        }
        status(false, t.music, detail, nullptr, nullptr, true);
        return;
    }
    if (!g_music.problem.empty()) {
        std::snprintf(detail, sizeof(detail), t.music_failed, g_music.problem.c_str());
        if (status(false, t.music, detail, t.music_ok, "##music_problem")) g_music.problem.clear();
    }
    if (music_open_ >= static_cast<int>(g_music.playlists.size())) music_open_ = -1;
    MusicChange change;
    if (music_open_ < 0) {
        music_list(g_music.playlists);
    } else {
        change = music_playlist(g_music.playlists[music_open_], static_cast<size_t>(music_open_));
    }
    lock.unlock();
    if (change) change_music(std::move(change));
}

// Titles can be edited without changing the numbered WAV filenames expected by the runtime.
// User titles are local text files, never included with the distributed source.
static std::string loading_track_title(int number) {
    const auto folder = loading_music_directory();
    const auto custom = folder / (std::to_wstring(number) + L".title");
    {
        std::ifstream input(custom, std::ios::binary);
        if (input) {
            std::string name;
            std::getline(input, name);
            if (!name.empty() && name.size() < 160) return name;
        }
    }
    // RIFF INFO/INAM is optional; most extracted PS2 WAVs have no title metadata.
    const auto wav = folder / (std::to_wstring(number) + L".wav");
    std::ifstream in(wav, std::ios::binary);
    char riff[12]{};
    if (in.read(riff, 12) && !std::memcmp(riff, "RIFF", 4) && !std::memcmp(riff + 8, "WAVE", 4)) {
        auto u32 = [](const char* p) -> uint32_t {
            return uint32_t(uint8_t(p[0])) | (uint32_t(uint8_t(p[1])) << 8) |
                   (uint32_t(uint8_t(p[2])) << 16) | (uint32_t(uint8_t(p[3])) << 24);
        };
        // Bound the metadata scan; never parse arbitrary-sized chunks into memory.
        for (int chunk = 0; chunk < 100 && in; ++chunk) {
            char hdr[8]{};
            if (!in.read(hdr, 8)) break;
            const uint32_t length = u32(hdr + 4);
            const auto next = in.tellg() + std::streamoff(length + (length & 1));
            if (!std::memcmp(hdr, "LIST", 4) && length >= 4 && length < 65536) {
                std::vector<char> data(length);
                if (in.read(data.data(), length) && !std::memcmp(data.data(), "INFO", 4)) {
                    size_t pos = 4;
                    while (pos + 8 <= data.size()) {
                        const uint32_t size = u32(data.data() + pos + 4);
                        if (size > data.size() - pos - 8) break;
                        if (!std::memcmp(data.data() + pos, "INAM", 4) && size > 0 && size < 160) {
                            std::string title(data.data() + pos + 8, size);
                            while (!title.empty() && (title.back() == '\0' || title.back() == '\r' || title.back() == '\n')) title.pop_back();
                            if (!title.empty()) return title;
                        }
                        pos += 8 + size + (size & 1);
                    }
                }
            }
            in.clear();
            in.seekg(next);
        }
    }
    return std::to_string(number) + ".wav";
}

// Two-level navigation: Music -> PS2 Loading Music -> Settings / Track Preferences.
// Both pages fit the fixed-size launcher panel; no scroll area is introduced.
void Launcher::refresh_loading_music_cache() {
    loading_installed_.fill(false);
    loading_track_count_ = 0;
    const auto music_dir = loading_music_directory();
    for (int n = 1; n <= 18; ++n) {
        const auto wav = music_dir / (std::to_wstring(n) + L".wav");
        std::error_code ec;
        if (std::filesystem::is_regular_file(wav, ec) && loading_wave_header(wav)) {
            loading_installed_[n] = true;
            loading_titles_[n] = loading_track_title(n);
            ++loading_track_count_;
        } else {
            loading_titles_[n] = std::to_string(n) + ".wav";
        }
    }
    loading_cache_valid_ = true;
}

void Launcher::page_loading_music() {
    const Texts& t = T();
    // Scan only on entry or after importing, never during normal frame rendering.
    if (!loading_cache_valid_) refresh_loading_music_cache();
    const auto music_dir = loading_music_directory();
    const bool has_music = loading_track_count_ > 0;
    const bool weighted = std::clamp(int(setting("loading_music_mode")), 0, 2) == 2;
    if (!has_music || !weighted) loading_section_ = 0;
    if (preview_.track()) preview_.volume(setting("volume"), setting("loading_music_volume"));
    const char* sections[] = {t.ps2_settings, t.ps2_track_preferences};
    ImGui::PushID("ps2_loading_subtabs");
    tabs(sections, has_music && weighted ? 2 : 1, &loading_section_);
    ImGui::PopID();

    if (loading_section_ == 1) {
        if (preview_.track() < 0) preview_.stop();
        const char* pages[] = {"1-6", "7-12", "13-18"};
        segmented("##ps2_weights_page", pages, 3, &loading_weight_page_);
        for (int n = loading_weight_page_ * 6 + 1; n <= loading_weight_page_ * 6 + 6; ++n) {
            const float top = origin_.y + cursor_;
            char key[48], id[48], preview_id[48];
            std::snprintf(key, sizeof(key), "loading_music_weight_%d", n);
            std::snprintf(id, sizeof(id), "##ps2_weight_%d", n);
            std::snprintf(preview_id, sizeof(preview_id), "##ps2_preview_%d", n);
            const auto wav = music_dir / (std::to_wstring(n) + L".wav");
            const bool installed = loading_installed_[n];
            const std::string& name = loading_titles_[n];
            const std::string shown = name.size() > 23 ? name.substr(0, 20) + "..." : name;
            text(body_bold_, px(18), ImVec2(origin_.x, top + px(2)), installed ? kInk : kDim, shown.c_str());
            if (!installed) {
                text(body_, px(14), ImVec2(origin_.x, top + px(24)), kDim, t.ps2_not_installed);
            } else if (name != std::to_string(n) + ".wav") {
                char filename[32];
                std::snprintf(filename, sizeof(filename), "%d.wav", n);
                text(body_, px(14), ImVec2(origin_.x, top + px(24)), kDim, filename);
            }
            if (installed) {
                const char* caption = preview_.track() == n ? t.ps2_stop : t.ps2_play;
                if (small_button(caption, ImVec2(origin_.x + px(156), top + px(2)), preview_id)) {
                    if (preview_.track() == n) preview_.stop();
                    else if (!preview_.start(n, wav)) loading_import_message_ = t.ps2_preview_failed;
                    preview_.volume(setting("volume"), setting("loading_music_volume"));
                }
                float weight = setting(key);
                if (slider(id, &weight, 0, 300, "%.0f%%")) set_setting(key, std::round(weight));
            } else {
                // Keep the same row height as installed tracks without an interactive slider.
                cursor_ += px(52);
                list_->AddLine(ImVec2(origin_.x, origin_.y + cursor_ - px(6)),
                               ImVec2(origin_.x + panel_width_, origin_.y + cursor_ - px(6)),
                               fade(IM_COL32(255, 255, 255, 16)));
            }
        }
        return;
    }

    if (preview_.track() > 0 && loading_section_ == 0) preview_.stop();
    row(t.ps2_loading_label, t.ps2_loading_sub);
    const char* toggle[] = {t.off, t.on};
    int enabled = setting("loading_music") != 0 ? 1 : 0;
    if (segmented("##ps2_enabled", toggle, 2, &enabled)) set_setting("loading_music", float(enabled));

    if (!has_music) {
        lead(t.ps2_no_tracks);
    } else {
        char count_label[80];
        std::snprintf(count_label, sizeof(count_label), t.ps2_tracks_found, loading_track_count_);
        lead(count_label);
        row(t.ps2_volume, t.ps2_volume_sub);
        float volume = setting("loading_music_volume");
        if (slider("##ps2_volume", &volume, 0, 100, "%.0f")) {
            set_setting("loading_music_volume", std::round(volume));
            preview_.volume(setting("volume"), setting("loading_music_volume"));
        }
        // A negative track ID identifies the Settings-page volume test (loops until stopped).
        const float test_y = origin_.y + cursor_;
        if (small_button(preview_.track() < 0 ? t.ps2_stop_test : t.ps2_test,
                         ImVec2(origin_.x, test_y), "##ps2_test_audio")) {
            if (preview_.track() < 0) preview_.stop();
            else {
                for (int n = 1; n <= 18; ++n) if (loading_installed_[n]) {
                    if (!preview_.start(-n, music_dir / (std::to_wstring(n) + L".wav")))
                        loading_import_message_ = t.ps2_test_failed;
                    preview_.volume(setting("volume"), setting("loading_music_volume"));
                    break;
                }
            }
        }
        cursor_ += px(44);
        row(t.ps2_fade, t.ps2_fade_sub);
        float fade = setting("loading_music_fade_seconds");
        if (slider("##ps2_fade", &fade, 0, 5, "%.2f s")) set_setting("loading_music_fade_seconds", std::round(fade * 20) / 20);
        row(t.ps2_playback_order, t.ps2_playback_sub);
        const char* modes[] = {t.ps2_in_order, t.ps2_random, t.ps2_weighted};
        int mode = std::clamp(int(setting("loading_music_mode")), 0, 2);
        if (segmented("##ps2_mode", modes, 3, &mode)) set_setting("loading_music_mode", float(mode));
    }
    // Import actions remain accessible before and after music has been installed.
    const float y = origin_.y + cursor_ + px(8);
    ImVec2 button_size;
    if (small_button(t.ps2_import_folder, ImVec2(origin_.x, y), "##ps2_folder", &button_size)) music_dialog_ = MusicDialog::kLoadingFolder;
    cursor_ += button_size.y + px(22);
    if (!loading_import_message_.empty()) lead(loading_import_message_.c_str());
}

// The question over everything before quitting, going back to the launcher or resetting the keys, and the notice of a
// crash at the start after it. Cancel (Close) is selected first.
// Left and right choose, A or Enter presses, B or Esc cancels.
void Launcher::confirm_dialog() {
    const Texts& t = T();
    const char *heading = nullptr, *detail = nullptr, *yes = nullptr;
    if (confirm_ == Confirm::kLauncher) {
        heading = t.back_to_launcher, detail = t.back_to_launcher_sub, yes = t.back_to_launcher_button;
    } else if (confirm_ == Confirm::kKeys) {
        heading = in_language("RESET THE KEYS?", "RIPRISTINARE I TASTI?", "RESTAURAR AS TECLAS?", "¿RESTABLECER LAS TECLAS?");
        detail = in_language("The keyboard goes back to the default keys; the ones you chose are lost.",
                             "La tastiera torna ai tasti predefiniti; quelli che hai scelto andranno persi.",
                             "O teclado volta às teclas padrão; as que você escolheu serão perdidas.",
                             "El teclado vuelve a las teclas predeterminadas; se perderán las que elegiste.");
        yes = in_language("RESET", "RIPRISTINA", "RESTAURAR", "RESTABLECER");
    } else if (confirm_ == Confirm::kCrash) {
        heading = in_language("CRASH DETECTED", "CRASH RILEVATO", "FALHA DETECTADA", "FALLO DETECTADO");
        detail = in_language("Last time mc3port closed because of an error. Report opens the form on GitHub and the folder with "
                             "mc3port-crash-report.zip, to attach to it. Nothing is sent by itself.",
                             "L'ultima volta mc3port si è chiuso per un errore. Segnala apre il modulo su GitHub e la cartella con "
                             "mc3port-crash-report.zip, da allegare. Niente viene inviato da solo.",
                             "Da última vez o mc3port fechou por causa de um erro. Relatar abre o formulário no GitHub e a pasta com "
                             "mc3port-crash-report.zip, para anexar. Nada é enviado sozinho.",
                             "La última vez mc3port se cerró por un error. Informar abre el formulario en GitHub y la carpeta con "
                             "mc3port-crash-report.zip, para adjuntarlo. Nada se envía solo.");
        yes = in_language("REPORT", "SEGNALA", "RELATAR", "INFORMAR");
    } else {
        heading = in_game_ ? t.exit_game : in_language("QUIT MC3PORT?", "USCIRE DA MC3PORT?", "SAIR DO MC3PORT?", "¿SALIR DE MC3PORT?");
        detail = in_game_ ? t.exit_lead : nullptr;
        yes = t.quit;
    }
    const char* no = confirm_ == Confirm::kCrash ? in_language("CLOSE", "CHIUDI", "FECHAR", "CERRAR")
                                                 : in_language("CANCEL", "ANNULLA", "CANCELAR", "CANCELAR");
    const char* labels[] = {no, yes};
    const ImVec2 screen(static_cast<float>(width_), static_cast<float>(height_));
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(screen);  // the whole screen: the mouse reaches nothing under it
    ImGui::Begin("##confirm", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                                           ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse |
                                           ImGuiWindowFlags_NoFocusOnAppearing);  // the page keeps its selection
    list_ = ImGui::GetWindowDrawList();
    g_alpha = ease_out((static_cast<float>(ImGui::GetTime()) - confirm_since_) / 0.2f);
    list_->AddRectFilled(ImVec2(0, 0), screen, fade(IM_COL32(4, 4, 6, 190)));

    const float pad = px(40), width = px(640), inner = width - 2 * pad, button_h = px(54);
    const float detail_h = detail ? measure(body_, px(21), detail, inner).y + px(14) : 0;
    const float height = pad + px(52) + detail_h + px(22) + button_h + pad;
    const ImVec2 a((screen.x - width) / 2, (screen.y - height) / 2 + px(14) * (1 - g_alpha)), b(a.x + width, a.y + height);
    list_->AddRectFilled(a, b, fade(IM_COL32(18, 18, 21, 252)));
    list_->AddRect(a, b, fade(IM_COL32(255, 255, 255, 28)), 0, 0, px(1));
    list_->AddRectFilled(a, ImVec2(b.x, a.y + px(3)), fade(kRed));
    text(black_, px(40), ImVec2(a.x + pad, a.y + pad - px(6)), kInk, heading);
    if (detail) text(body_, px(21), ImVec2(a.x + pad, a.y + pad + px(52)), kDim, detail, inner);

    int pressed = -1;
    float x = a.x + pad;
    const float y = b.y - pad - button_h;
    for (int i = 0; i < 2; ++i) {
        const ImVec2 size = measure(black_, px(26), labels[i]), c(x, y), d(x + size.x + px(60), y + button_h);
        ImGui::SetCursorScreenPos(c);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##answer", ImVec2(d.x - c.x, d.y - c.y))) pressed = i;
        const ImVec2 mouse = ImGui::GetIO().MouseDelta;
        if (ImGui::IsItemHovered()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (mouse.x != 0 || mouse.y != 0) confirm_yes_ = i == 1;
        }
        const float on = anim(ImGui::GetID("##on"), confirm_yes_ == (i == 1), 16);
        ImGui::PopID();
        skewed_rect(list_, c, d, mix(IM_COL32(255, 255, 255, 24), kRed, on), mix(IM_COL32(255, 255, 255, 24), kRedDark, on));
        if (on > 0.01f) list_->AddRectFilled(ImVec2(c.x, d.y + px(3)), ImVec2(d.x, d.y + px(6)), fade(IM_COL32_WHITE, on));
        text(black_, px(26), ImVec2(c.x + px(30) + button_h * 0.1f, c.y + (button_h - size.y) / 2), mix(kDim, IM_COL32_WHITE, on), labels[i]);
        x = d.x + px(22);
    }
    if (ImGui::GetFrameCount() != confirm_frame_) {  // not the key that opened it; no repeats, a held A would answer too
        const auto key = [](std::initializer_list<ImGuiKey> keys) {
            return std::any_of(keys.begin(), keys.end(), [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); });
        };
        if (key({ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft})) confirm_yes_ = false;
        if (key({ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight})) confirm_yes_ = true;
        if (key({ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_GamepadFaceDown})) pressed = confirm_yes_ ? 1 : 0;
        if (key({ImGuiKey_Escape, ImGuiKey_GamepadFaceRight})) pressed = 0;
    }
    g_alpha = 1;
    ImGui::End();
    if (pressed < 0) return;
    const Confirm what = confirm_;
    confirm_ = Confirm::kNone;
    if (pressed == 0) return;
    if (what == Confirm::kLauncher) {
        back_to_launcher();
    } else if (what == Confirm::kKeys) {
        reset_key_bindings();
    } else if (what == Confirm::kCrash) {
        report_problem();
    } else if (in_game_) {
        log_line("game menu: exit");
        end_process(0);
    } else {
        done_ = true;
    }
}

void Launcher::frame_in_game(float now) {
    const Texts& t = T();
    const ImVec2 screen(static_cast<float>(width_), static_cast<float>(height_));
    const float since = now - start_time_;

    // The paused game, darker, and darkest under the menu on the left.
    const float dim = ease_out(since / 0.3f);
    ImDrawList* back = ImGui::GetBackgroundDrawList();
    back->AddRectFilled(ImVec2(0, 0), screen, IM_COL32(0, 0, 0, static_cast<int>(120 * dim)));
    const ImU32 shade = IM_COL32(4, 4, 6, static_cast<int>(210 * dim)), clear = IM_COL32(4, 4, 6, 0);
    back->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(screen.x * 0.55f, screen.y), shade, clear, clear, shade);

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(screen);
    ImGui::Begin("##game_menu", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    list_ = ImGui::GetWindowDrawList();
    g_confirming = confirming();
    // The launcher's entrance, twice as quick.
    header(since * 2);
    const char* labels[] = {t.resume, t.settings, t.controls, t.cheats, t.menu_launcher, t.quit};
    const Page targets[] = {Page::kPlay, Page::kSettings, Page::kControls, Page::kCheats, Page::kLauncher, Page::kQuit};
    side_menu(now, since * 2, labels, targets, 6);
    panel(now, since * 2);
    bottom_bar(since * 2);
    g_alpha = 1;
    ImGui::End();
    if (confirming()) {
        confirm_dialog();
        return;
    }

    // Back: from the page to the menu, then to the pause page, then to the game. Start resumes from anywhere.
    if (rebinding_ < 0 && !resuming_ && cancel_frame_ != ImGui::GetFrameCount()) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight)) {
            if (!menu_has_focus_) {
                back_to_menu();
            } else if (page_ != Page::kPlay) {
                page_ = Page::kPlay;
                menu_cursor_ = 0;
                page_since_ = now;
            } else {
                resume();
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadStart)) resume();
    }
    leave_page_on_left();
}

// --- the legal screen: the game's own, drawn again with mc3port's credit (setting legal_screen, legal_screen.h) ---

struct LegalScreen {
    std::mutex mutex;
    std::shared_ptr<const LegalPage> page;       // under `mutex`: none = the game's own screen
    std::atomic<ULONGLONG> opened{0}, closed{0};  // GetTickCount64 of the game's screen; 0 = not yet
    std::atomic<uint32_t> frame{0};              // frames shown when it opened
} g_legal;

// The page to draw now, none when the game's picture is to show.
std::shared_ptr<const LegalPage> legal_page_up() {
    std::lock_guard<std::mutex> lock(g_legal.mutex);
    if (!g_legal.page || setting("legal_screen") == 0) return nullptr;  // 0: the game's own (issue 40)
    // Opening the next screen's file, the game's has faded to black: the next one shows a couple of frames later.
    if (g_legal.closed) return nullptr;
    // Never left up for good, should the game not open another screen: well after its own end.
    return nv2a_frames_shown() - g_legal.frame < static_cast<uint32_t>(g_legal.page->end) + 300 ? g_legal.page : nullptr;
}

void Launcher::upload_legal(const std::shared_ptr<const LegalPage>& page) {
    legal_drawn_ = page;
    legal_atlas_.clear();
    for (const LegalPage::Atlas& atlas : page->atlases) {
        std::vector<uint8_t> bgra(atlas.coverage.size() * 4, 255);
        for (size_t i = 0; i < atlas.coverage.size(); ++i) bgra[i * 4 + 3] = static_cast<uint8_t>(atlas.coverage[i] * 17);  // 0 to 15
        legal_atlas_.push_back(picture_texture(device_.Get(), context_.Get(), bgra, atlas.side, atlas.side, false));
    }
    legal_star_ = dxt_texture(device_.Get(), page->star);
    legal_dolby_ = dxt_texture(device_.Get(), page->dolby);
    // As the game's own screen shows it: the player's replacement first, else mc3port's.
    legal_logo_ = replaced_logo(device_.Get(), context_.Get(), true);
    if (!legal_logo_) legal_logo_ = dxt_texture(device_.Get(), page->logo);
}

// The whole screen over the game's, from black: the squares, the lines going up, the logo, and the fades, as measured
// on the game's own, frame by frame. Everything below is in its 720 x 480.
void Launcher::draw_legal_screen(const std::shared_ptr<const LegalPage>& page) {
    const ShownPicture shown = renderer_shown_picture();
    if (shown.surface_width <= 0 || shown.surface_height <= 0 || shown.window_width <= 0) return;
    if (page != legal_drawn_) upload_legal(page);
    // The squares fill the frame's width; the rest is laid about its middle, as the game's movie shows: narrowed with
    // setting hud_aspect in 16:9 and wider (this screen has no 3D scene, so it is shown 16:9 at most), else 32/27 wider
    // (4:3, or hud_aspect off).
    const float frame_width = static_cast<float>(shown.width);
    const bool narrowed = hud_aspect_on() && renderer_aspect() > 16.0f / 9.0f - 0.01f;
    const float across = frame_width / 720 * (narrowed ? 1.0f : 32.0f / 27.0f);
    const auto window = [&](float x, float y) {  // x in the frame's width, y in 480ths
        return ImVec2(shown.window_left + (x - shown.surface_left) * shown.window_width / shown.surface_width,
                      shown.window_top + (y * shown.height / 480 - shown.surface_top) * shown.window_height / shown.surface_height);
    };
    const auto at = [&](float x, float y) { return window(frame_width / 2 + (x - 360) * across, y); };
    const auto texture = [](const ComPtr<ID3D11ShaderResourceView>& view) {
        return ImTextureRef(reinterpret_cast<ImTextureID>(view.Get()));
    };
    const ImVec2 first(shown.window_left, shown.window_top),
        last(shown.window_left + shown.window_width, shown.window_top + shown.window_height);
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    list->PushClipRect(first, last);
    list->AddRectFilled(first, last, IM_COL32_BLACK);

    const float frame = static_cast<float>(nv2a_frames_shown() - g_legal.frame);
    // 26 x 26 squares every 30 on the movie's 640 wide stage, each pulsing red every 32 frames, in a repeating order.
    const auto square = [&](int column, int row) {
        constexpr int kPhase[4] = {31, 26, 21, 1}, kShift[3] = {3, 0, 1};
        const int phase = kPhase[(column + 1 + kShift[row % 3]) % 4];
        const int red = static_cast<int>(std::lround(22 + 22 * std::cos(6.2831853f * (frame - phase) / 32)));
        const float x = 20.0f + 30 * column, y = 132.5f + 30 * row;
        const float scale = frame_width / 640;
        list->AddRectFilled(window(x * scale, y), window((x + 26) * scale, y + 26), IM_COL32(red, 0, 0, 255));
    };
    for (int row = 0; row < 11; ++row) {
        for (int column = -1; column < 21; ++column) square(column, row);
    }

    const float scrolled = kLegalScrollStart - legal_travel(*page, frame);
    for (const LegalPage::Letter& letter : page->letters) {
        const float y = letter.y + scrolled;
        if (y > 480 || y + letter.height < 140 || letter.atlas >= legal_atlas_.size() || !legal_atlas_[letter.atlas]) continue;
        list->AddImage(texture(legal_atlas_[letter.atlas]), at(letter.x, y), at(letter.x + letter.width, y + letter.height),
                       ImVec2(letter.u0, letter.v0), ImVec2(letter.u1, letter.v1),
                       letter.credit ? IM_COL32(255, 255, 255, 255) : IM_COL32(150, 150, 150, 255));  // the port's line stands out
    }
    const auto picture = [&](const ComPtr<ID3D11ShaderResourceView>& view, float x, float y, float width, float height) {
        if (view) list->AddImage(texture(view), at(x, y), at(x + width, y + height));
    };
    picture(legal_star_, page->star_x, page->star_y + scrolled, 17.4f, 19.3f);
    picture(legal_dolby_, 302.9f, page->dolby_y + scrolled, 126.0f, 65.3f);

    // Black over all of that above 222 and under 420, and the logo on it.
    constexpr ImU32 kClear = IM_COL32(0, 0, 0, 0);
    const float left = first.x, right = last.x;
    list->AddRectFilled(first, ImVec2(right, at(0, 159).y), IM_COL32_BLACK);
    list->AddRectFilledMultiColor(ImVec2(left, at(0, 159).y), ImVec2(right, at(0, 222).y), IM_COL32_BLACK, IM_COL32_BLACK, kClear, kClear);
    list->AddRectFilledMultiColor(ImVec2(left, at(0, 420).y), ImVec2(right, at(0, 468).y), kClear, kClear, IM_COL32_BLACK, IM_COL32_BLACK);
    list->AddRectFilled(ImVec2(left, at(0, 468).y), last, IM_COL32_BLACK);
    square(-1, 0), square(0, 0);  // the game leaves these two out of the dark
    picture(legal_logo_, 118.5f, 33.1f, 479.3f, 145.0f);

    const float level =
        std::clamp(frame / kLegalFadeFrames, 0.0f, 1.0f) * std::clamp((page->end - frame) / kLegalFadeFrames, 0.0f, 1.0f);
    list->AddRectFilled(first, last, IM_COL32(0, 0, 0, static_cast<int>(std::lround((1 - level) * 255))));
    list->PopClipRect();
}

constexpr float kMenuHintEnd = 10;  // seconds after the game's first frame

// "F1 · Back+Start: in-game menu" in the top left corner while the game starts, fading in and out.
void Launcher::draw_menu_hint(float now) {
    g_alpha = std::clamp(std::min(now - 1.0f, kMenuHintEnd - now) / 0.6f, 0.0f, 1.0f);
    const float size = std::max(15.0f, px(20)), pad = size * 0.45f;
    const char* label = T().menu_key;
    ImDrawList* list = ImGui::GetForegroundDrawList();
    const ImVec2 f1_size = body_bold_->CalcTextSizeA(size, FLT_MAX, 0, "F1");
    const ImVec2 or_size = body_->CalcTextSizeA(size, FLT_MAX, 0, "\xC2\xB7");
    const ImVec2 plus_size = body_->CalcTextSizeA(size, FLT_MAX, 0, "+");
    const ImVec2 label_size = body_->CalcTextSizeA(size, FLT_MAX, 0, label);
    const float icon_h = size * 1.15f;
    const float back_w = pad_icon(list, "Back", ImVec2(0, 0), icon_h, false), start_w = pad_icon(list, "Start", ImVec2(0, 0), icon_h, false);
    const float keys_w = f1_size.x + pad * 1.2f + pad * 0.8f + or_size.x + pad * 0.8f + back_w + pad * 0.4f + plus_size.x + pad * 0.4f + start_w;
    const ImVec2 a(px(32), px(28));
    const ImVec2 b(a.x + keys_w + label_size.x + pad * 5, a.y + f1_size.y + pad * 2);
    list->AddRectFilled(a, b, fade(IM_COL32(8, 8, 10, 190)), size * 0.25f);
    list->AddRectFilled(a, ImVec2(a.x + size * 0.18f, b.y), fade(kRed));
    float x = a.x + pad * 1.5f;
    const float text_y = a.y + pad, icon_y = a.y + pad + f1_size.y / 2 - icon_h / 2;
    list->AddRectFilled(ImVec2(x, a.y + pad * 0.6f), ImVec2(x + f1_size.x + pad * 1.2f, b.y - pad * 0.6f), fade(kChrome), size * 0.2f);
    list->AddText(body_bold_, size, ImVec2(x + pad * 0.6f, text_y), fade(IM_COL32(6, 6, 7, 255)), "F1");
    x += f1_size.x + pad * 1.2f + pad * 0.8f;
    list->AddText(body_, size, ImVec2(x, text_y), fade(kDim), "\xC2\xB7");
    x += or_size.x + pad * 0.8f;
    x += pad_icon(list, "Back", ImVec2(x, icon_y), icon_h) + pad * 0.4f;
    list->AddText(body_, size, ImVec2(x, text_y), fade(kInk), "+");
    x += plus_size.x + pad * 0.4f;
    x += pad_icon(list, "Start", ImVec2(x, icon_y), icon_h);
    list->AddText(body_, size, ImVec2(x + pad * 1.4f, text_y), fade(kInk), label);
    g_alpha = 1;
}

// Frames per second in the top right corner (setting fps_counter): the game's frames, not the presents.
void Launcher::draw_frame_counter(float now) {
    const uint32_t frames = nv2a_frames_shown();
    if (counted_since_ < 0 || now < counted_since_) {
        counted_since_ = now;
        counted_frames_ = frames;
    } else if (now - counted_since_ >= 0.5f) {
        frames_per_second_ = static_cast<float>(frames - counted_frames_) / (now - counted_since_);
        counted_since_ = now;
        counted_frames_ = frames;
    }
    char label[24];
    std::snprintf(label, sizeof(label), "%.0f FPS", frames_per_second_);
    const float size = std::max(16.0f, px(22));
    const ImVec2 extent = body_bold_->CalcTextSizeA(size, FLT_MAX, 0, label);
    const ImVec2 at(static_cast<float>(width_) - extent.x - size, size * 0.6f);
    ImDrawList* list = ImGui::GetForegroundDrawList();
    list->AddRectFilled(ImVec2(at.x - size * 0.4f, at.y - size * 0.2f),
                        ImVec2(at.x + extent.x + size * 0.4f, at.y + extent.y + size * 0.2f), IM_COL32(0, 0, 0, 150), size * 0.2f);
    list->AddText(body_bold_, size, at, kInk, label);
}

void Launcher::overlay(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11RenderTargetView* target, UINT width,
                       UINT height) {
    if (!device_) {  // the first frame: ImGui on the renderer's device
        std::lock_guard<std::recursive_mutex> lock(g_ui_mutex);
        device_ = device;
        context_ = context;
        QueryPerformanceCounter(&clock_start_);
        start_imgui();
        if (!disc_path_.empty()) start_art_loader(disc_path_);
        log_line("game menu: ready (F1, or Back+Start on a controller)");
    }
    LARGE_INTEGER frequency, counter;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    const float now = static_cast<float>(counter.QuadPart - clock_start_.QuadPart) / static_cast<float>(frequency.QuadPart);
    now_ = now;
    input_menu_combo_poll();  // Back+Start, at the frame rate rather than the game's polling pace

    if (toggle_requested_.exchange(false)) {
        if (visible_) {
            resume();
        } else {
            open_requested_ = true;
        }
    }
    if (open_requested_.exchange(false) && !visible_) {
        visible_ = true;
        resuming_ = false;
        page_ = Page::kPlay;
        confirm_ = Confirm::kNone;
        page_since_ = start_time_ = now;
        rebinding_ = -1;
        menu_has_focus_ = true;
        menu_cursor_ = 0;
        game_pause(true);
        stop_rumble();
        opening_buttons_held_ = true;
        std::lock_guard<std::recursive_mutex> lock(g_ui_mutex);
        ImGui::GetIO().ClearInputKeys();  // the key that opened the menu, and keys held in the game
        log_line("game menu: open");
    }
    if (visible_ && resuming_ && (closing_inputs_released(xinput_get_state_) || now - resume_since_ > 1.5f)) {
        visible_ = false;
        resuming_ = false;
        g_capturing = false;
        counted_since_ = -1;
        game_pause(false);
        log_line("game menu: closed");
    }
    const bool counter_on = setting("fps_counter") != 0;
    const bool hint_on = now < kMenuHintEnd;  // how to open the menu, for the first seconds of the game
    hud_settings_refresh();  // hud_style 0/1 and hud_aspect changed in the menu apply from this frame
    const bool hud_on = hud_enabled() || hud_song_title_shown();
    const std::shared_ptr<const LegalPage> legal = legal_page_up();
    if (!visible_ && !counter_on && !hint_on && !hud_on && !legal) return;

    width_ = width;
    height_ = height;
    scale_ = launcher_scale(static_cast<float>(width), static_cast<float>(height));
    upload_art();
    {
        std::lock_guard<std::recursive_mutex> lock(g_ui_mutex);
        configure_navigation();
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        poll_gamepads(now);
        ImGui::NewFrame();
        if (hud_on) hud_draw(ImGui::GetBackgroundDrawList(), HudFonts{heading_, body_bold_});  // under the menu
        if (legal) draw_legal_screen(legal);
        if (visible_) {
            frame_in_game(now);
        } else {
            if (counter_on) draw_frame_counter(now);
            if (hint_on) draw_menu_hint(now);
        }
        ImGui::Render();
    }
    context->OMSetRenderTargets(1, &target, nullptr);
    const D3D11_VIEWPORT viewport{0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
    context->RSSetViewports(1, &viewport);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

std::optional<GameDisc> Launcher::run() {
    if (!start_graphics()) {
        log_line("launcher: Direct3D 11 is not available; asking for the disc with dialogs");
        stop_graphics();
        return open_game_disc(exe_directory_);
    }
    nv2a_set_window_hook(window_hook);
    system_ = detect_system(window_);
    if (system_.height > 0) {
        char line[192];
        std::snprintf(line, sizeof(line), "%s \xC2\xB7 %dx%d \xC2\xB7 %d Hz", system_.gpu.c_str(), system_.width,
                      system_.height, system_.hz);  // not the memory: a 32-bit process is told 3 GB at most
        system_line_ = line;
    }
    if (settings_file_new()) apply_auto();  // a first start: fitted to this PC
    disc_ = find_game_disc(exe_directory_, disc_problem_);
    move_prompt_ = old_data_in_use();
    wizard_ = !disc_ || move_prompt_;
    focus_panel_ = wizard_;  // the guide's button already selected: one press of A
    if (disc_) start_art_loader(disc_->path);
    // Without a disc yet (a first start) mc3port's own logo, which comes with the port: only the name was written.
    else logo_ = replaced_logo(device_.Get(), context_.Get(), true);
    if (setting("check_updates") != 0) update_thread_ = std::thread(check_for_updates, &updates_);
    std::error_code no_helper;
    if (std::filesystem::exists(program_directory() / L"upscale64.exe", no_helper)) {
        dlss_thread_ = std::thread([this] { dlss_ready_ = dlss_available() ? 1 : 0; });
    } else {
        dlss_ready_ = -2;  // experimental: the rows only where upscale64.exe is (not in the release packages yet)
    }
    char page[16] = {};  // MC3_LAUNCHER_PAGE=settings|controls|cheats|codes|about: test screenshots
    if (GetEnvironmentVariableA("MC3_LAUNCHER_PAGE", page, sizeof(page)) && !wizard_) {
        cheats_tab_ = !std::strcmp(page, "codes") ? 1 : 0;
        char tab[4] = {};  // MC3_LAUNCHER_TAB=0..5: the settings tab
        if (GetEnvironmentVariableA("MC3_LAUNCHER_TAB", tab, sizeof(tab))) settings_tab_ = std::clamp(std::atoi(tab), 0, 5);
        page_ = !std::strcmp(page, "settings") ? Page::kSettings : !std::strcmp(page, "controls") ? Page::kControls
                : !std::strcmp(page, "about") ? Page::kAbout : !std::strcmp(page, "cheats") || cheats_tab_ ? Page::kCheats : Page::kPlay;
    }
    music_ = std::make_unique<LauncherMusic>();
    log_line("launcher: open (%s)", disc_ ? "disc found" : "first-run guide");

    LARGE_INTEGER frequency, start, now;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    float last = 0;
    while (!done_) {
        QueryPerformanceCounter(&now);
        const float time = static_cast<float>(now.QuadPart - start.QuadPart) / static_cast<float>(frequency.QuadPart);
        const float dt = std::min(time - last, 0.1f);
        last = time;
        if (IsIconic(window_)) {
            music_->update(dt, 0);
            Sleep(30);
            continue;
        }
        music_->update(dt, setting("launcher_mute") != 0 ? 0.0f : 1.0f);
        resize_if_needed();
        upload_art();
        {
            std::lock_guard<std::recursive_mutex> lock(g_ui_mutex);
            configure_navigation();
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            poll_gamepads(time);
            ImGui::NewFrame();
            if (start_time_ == 0) {
                start_time_ = page_since_ = time;
                if (crash_report_ready()) ask(Confirm::kCrash);
            }
            frame(time, dt);
            ImGui::Render();
        }
        draw_background(time);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        swap_chain_->Present(1, 0);
        if (install_requested_) {  // outside the lock, like the dialogs
            install_requested_ = false;
            install_update();
        }
        if (choose_disc_requested_) {  // outside the lock: see choose_disc
            choose_disc_requested_ = false;
            run_disc_dialog();
        }
        if (music_dialog_ != MusicDialog::kNone) {
            const MusicDialog dialog = std::exchange(music_dialog_, MusicDialog::kNone);
            if (dialog == MusicDialog::kLoadingFolder) {
                const auto chosen = ask_for_music(window_, true);
                if (!chosen.empty()) {
                    loading_import_message_ = install_loading_folder(chosen[0]);
                    loading_cache_valid_ = false;
                }
                continue;
            }
            const std::vector<std::filesystem::path> chosen = ask_for_music(window_, dialog == MusicDialog::kFolder);
            if (!chosen.empty()) {
                change_music(dialog == MusicDialog::kFolder
                                 ? import_folder_change(chosen[0])
                                 : add_songs_change(chosen, dialog == MusicDialog::kAddSongs ? music_dialog_index_ : SIZE_MAX));
            }
        }
    }
    finish_music();
    log_line("launcher: %s", play_ ? "play" : "quit");
    stop_graphics();
    return play_ ? std::move(disc_) : std::nullopt;
}

Launcher* g_game_menu = nullptr;  // start_game_menu; lives as long as the game
bool g_game_window_was_active = false;  // the game window has been in front (game_window_hook)

// The game window's messages: F1 opens and closes the menu, the window going to the background opens it (setting
// pause_in_background); while it is open, the launcher's input handling.
bool game_window_hook(HWND window, UINT message, WPARAM wparam, LPARAM lparam, LRESULT* result) {
    if (message == WM_KEYDOWN && wparam == VK_F1 && !g_capturing) {
        if (!(lparam & (1 << 30))) g_game_menu->request_toggle();  // not on auto-repeat
        *result = 0;
        return true;
    }
    // Only once the window has been in front: under Wine/XWayland it may open without focus and be told so at once,
    // which paused the game before it was ever shown (mc3port issue 49).
    if (message == WM_ACTIVATEAPP && wparam) g_game_window_was_active = true;
    if (message == WM_ACTIVATEAPP && !wparam && g_game_window_was_active && setting("pause_in_background") != 0)
        g_game_menu->request_open();
    return g_game_menu->visible() && window_hook(window, message, wparam, lparam, result);
}

void draw_game_menu(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11RenderTargetView* target, uint32_t width,
                    uint32_t height) {
    g_game_menu->overlay(device, context, target, width, height);
}

}  // namespace

std::optional<GameDisc> run_launcher(HWND window, const std::filesystem::path& exe_directory) {
    Launcher launcher(window, exe_directory);
    return launcher.run();
}

void start_game_menu(HWND window, const std::filesystem::path& disc_path) {
    g_game_menu = new Launcher(window, program_directory(), true);
    g_game_menu->set_disc_path(disc_path);
    g_game_window_was_active = GetForegroundWindow() == window;  // the launcher's window, often already in front
    nv2a_set_window_hook(game_window_hook);
    renderer_set_overlay(draw_game_menu);
}

void game_menu_open() {
    if (g_game_menu) g_game_menu->request_open();
}

void legal_screen_opened(const std::string& path, const std::vector<uint8_t>& file) {
    std::shared_ptr<LegalPage> page;
    std::string why = "legal_screen 0";
    if (setting("legal_screen") != 0) {
        page = std::make_shared<LegalPage>();
        why = "a mod's file";
        if (file.empty() || !legal_page_read(path, file, *page, why)) page.reset();
    }
    if (page) log_line("legal screen: opened, drawn by mc3port with its credit");
    else log_line("legal screen: opened, the game's own (%s)", why.c_str());
    std::lock_guard<std::mutex> lock(g_legal.mutex);
    g_legal.page = std::move(page);
    g_legal.closed = 0;
    g_legal.frame = nv2a_frames_shown();
    g_legal.opened = GetTickCount64();
}

void legal_screen_closed() {
    if (!g_legal.opened || g_legal.closed) return;
    g_legal.closed = GetTickCount64();
    log_line("legal screen: closed after %.1f s (frame %u)", static_cast<double>(g_legal.closed - g_legal.opened) / 1000.0,
             nv2a_frames_shown());
}

}  // namespace xport::pc
