/* The start-up launcher (launcher.cpp): opens in the game window before anything loads, picks the game files and
 * the PC options, and keeps them in ncaa06.ini beside the exe. Escape in the game comes back to it (main.c
 * leave_game: a new process, since the recompiled runtime cannot be set up twice in one). */
#ifndef NCAA_LAUNCHER_H
#define NCAA_LAUNCHER_H

#ifdef __cplusplus
extern "C" {
#endif

enum { NCAA_ASPECT_4_3, NCAA_ASPECT_16_9, NCAA_ASPECT_STRETCH };

typedef struct {
    char game_dir[1024];     /* game=       "" = game_files or game, beside the exe or in a folder above it */
    char save_dir[1024];     /* saves=      "" = `saves` beside the game's folder */
    int  fullscreen;         /* fullscreen= the display's own size, borderless */
    int  window_w, window_h; /* window=     WxH */
    int  aspect;             /* aspect=     4:3 | 16:9 | stretch */
    int  msaa;               /* msaa=       1 (off), 2, 4, 8 */
    int  aniso;              /* aniso=      1 (the game's own), 2, 4, 8, 16 */
    int  scale;              /* resolution= auto (0) or 1..8 x the game's 640x480 */
    int  mute;               /* mute=       1 = no sound */
    int  show_launcher;      /* launcher=   0 = straight into the game */
    int  colors;             /* colors=     the launcher's school colors (kSchools, by name) */
} NcaaSettings;

void ncaa_settings_load(NcaaSettings *s);
void ncaa_settings_save(const NcaaSettings *s);
/* The game's folder in effect, no trailing slash. */
void ncaa_settings_game_dir(const NcaaSettings *s, char *out, int size);

/* Runs the launcher in the game window (gfx_open done) until KICKOFF (1; settings saved) or QUIT / the window
 * closing (0). Tests: NCAA_LAUNCHER_TEST=<seconds>[:<page 0-4>][:quit] presses KICKOFF (or QUIT) by itself after
 * that time; NCAA_LAUNCHER_SHOT=<file.bmp>: its last frame; NCAA_LAUNCHER_MOUSE="<ms>:<move|down|up>:<x>:<y>,..."
 * and "<ms>:shot:<file.bmp>": a scripted mouse; NCAA_LAUNCHER_IMAGE=<iso>: as if dropped on the window. */
int ncaa_launcher_run(NcaaSettings *s);

#ifdef __cplusplus
}
#endif
#endif
