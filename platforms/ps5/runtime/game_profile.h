/* ScriptHook VI PS5 — the game-address profile (the in-game model's one build-specific seam).
 *
 * The menu does NOT draw into the flip buffer and does NOT mask pad bits. It installs three in-game hooks
 * and drives the game's own systems:
 *   - DRAW  : builds AS3 display objects inside the game's Scaleform/GFx HUD movie (CreateObject /
 *             SetMember / GetMember / Invoke), so it gets the game's fonts, textures and compositing.
 *   - PAD   : hooks the scePadReadState import (GOT slot) to read raw buttons, and blocks the game by
 *             calling the DISABLE_CONTROL_ACTION native handler for the overlapping actions each frame.
 *   - TICK  : detours a call-site inside a native the game runs once per frame, giving a script-thread
 *             context for the menu logic.
 *
 * Every one of those is reached through a GAME ADDRESS that is specific to one PS5 game build. This struct
 * is the complete list. The loader resolves it (signature scan against work/game_prospero_master.elf, the
 * self2elf dump) and writes it into the shared control page; the runtime and the hooks read it from there.
 * Until a PS5 dump exists every field is 0 and the Scaleform backend / hooks are inert — the image still
 * maps, the engine still ticks, and the CPU-rasterizer draw path (runtime/draw.h) remains the fallback.
 *
 * C and C++ compatible: the loader (payload/, C) fills it; the runtime (C++) reads it.
 */
#ifndef SHVI_PS5_GAME_PROFILE_H
#define SHVI_PS5_GAME_PROFILE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Bumped whenever the field layout changes, so the loader and the mapped runtime can't disagree about the
 * control page they share. */
#define SHVI_PS5_PROFILE_ABI 1

/* ---- Resolved RVAs for the analysed build (sub_story, SDK 7.00) ------------------------------------- *
 * All values are RVAs (ELF vaddr); the runtime address is `game_base + RVA`, where the loader reads
 * game_base from the target's first executable mapping. These are build-specific: regenerate per game
 * update. Sources (2026-11-29):
 *   [tsv]   analysis/gta6_ps5/natives_ps5_named.tsv (the crossmapped native handlers, ps5_rva column).
 *   [got]   DT_JMPREL parse of game_prospero_master.elf (the import GOT slots).
 *   [derived] Derived offline by cross-binary correlation; confirm at runtime before relying on it. The GFx
 *           SetMember/Invoke entries are also confirmed by an offline RIP-xref sweep of the member-name
 *           strings. Data-pointer fields that are not yet resolved stay TODO. */
#define SHVI_PS5_BUILD_SUBSTORY 0 /* TODO: the build id, for the sanity check */

/* Native handlers — called by address with a rage::ViNativeContext {args*, ret*, argc}. */
#define SHVI_PS5_RVA_DISABLE_CONTROL 0x6C32120ull /* [tsv] PAD::DISABLE_CONTROL_ACTION, verified-high argc3 */
#define SHVI_PS5_RVA_PLAYER_PED_ID   0x6C7C1D0ull /* [tsv+derived] PLAYER::PLAYER_PED_ID (tick anchor) */
#define SHVI_PS5_RVA_PLAY_SOUND      0x1F12970ull /* [derived] HUD sound-play fn, for nav feedback */
#define SHVI_PS5_RVA_SCRIPT_VM_RUN   0xF8ECA0ull  /* [anchor] script_vm_run (530-case switch @ +0xF8EDA9) */

/* Pad import GOT slot (JUMP_SLOT for NID YndgXqQVV7c = scePadReadState). */
#define SHVI_PS5_RVA_PAD_GOT_SLOT    0xA3EA780ull /* [got] */

/* Scaleform / GFx HUD API — [derived]; SetMember/Invoke also confirmed by the offline sweep. */
#define SHVI_PS5_RVA_GFX_CREATE_OBJECT 0x1D4F9B0ull /* CreateObject(movie, outVal, className, argv, argc) */
#define SHVI_PS5_RVA_GFX_SET_MEMBER    0x1D4C170ull /* SetMember(movie, obj, name, valuePtr)  [sweep ✓] */
#define SHVI_PS5_RVA_GFX_GET_MEMBER    0x1D49810ull /* GetMember(movie, obj, name, outValPtr) */
#define SHVI_PS5_RVA_GFX_INVOKE        0x1D516D0ull /* Invoke(movie, obj, retPtr, method, argv, argc)  [sweep ✓] */

/* Game HUD-manager notification methods — [derived]; the singleton pointer itself is data (see below). */
#define SHVI_PS5_RVA_HUD_HELP          0x5312040ull /* help-text */
#define SHVI_PS5_RVA_HUD_FEED          0x5312B80ull /* feed / ticker */
#define SHVI_PS5_RVA_HUD_BIG_MESSAGE   0x5311C60ull /* centre big-message */
#define SHVI_PS5_RVA_HUD_OBJECTIVE     0x327A5C0ull /* objective text */

/* Data globals — resolve independently of the code addresses (IDA 9.5 session). Hints are approximate RVAs
 * to confirm against. */
#define SHVI_PS5_RVA_HUD_MANAGER_PTR 0xA3E9FA8ull /* candidate: first global deref'd by the help fn; confirm at runtime */
#define SHVI_PS5_RVA_HUD_MOVIE_ROOT  0x0ull /* hint: HUD movie list walk starts near 0xEB6FED0 */
#define SHVI_PS5_RVA_TXD_STORE       0x0ull /* hint: texture store near 0xEB923E8 */

/* Magic at the head of the control page: identifies a SHVI control page and
 * doubles as the "already loaded" guard. */
#define SHVI_PS5_CTRL_MAGIC 0x3249565348535356ull /* "SVSHSVI2" LE-ish; any distinct 8 bytes */

/* All addresses are absolute runtime addresses in the game process (0 = unresolved). Grouped by the
 * subsystem that uses them. */
typedef struct shvi_ps5_game_profile {
    uint32_t abi;        /* == SHVI_PS5_PROFILE_ABI */
    uint32_t build;      /* game build id, for logging / sanity */

    /* ---- Scaleform / GFx HUD draw ------------------------------------------------------------------ *
     * Argument order is given per field. All take the HUD movie handle as the first argument. */
    uintptr_t gfx_create_object; /* CreateObject(movie, outVal, "flash.display.Sprite"/Shape/TextField/..) */
    uintptr_t gfx_set_member;    /* SetMember(movie, obj, name, valuePtr) : x,y,width,height,alpha,htmlText.. */
    uintptr_t gfx_get_member;    /* GetMember(movie, obj, name, outValPtr) : textWidth, textHeight */
    uintptr_t gfx_invoke;        /* Invoke(movie, obj, retPtr, method, argsPtr, argc) : addChild, graphics.* */
    uintptr_t hud_movie_root;    /* where the HUD movie list walk starts (find_hud); 0 => no movie found */
    uintptr_t txd_store;         /* texture-dictionary store base, to gate img:// loads on a loaded dict */

    /* ---- Native handler invocation (control blocking, sounds, feature natives) ---------------------- *
     * Handlers are called by address with a rage::ViNativeContext {args*, ret*, argc}. */
    uintptr_t native_disable_control; /* DISABLE_CONTROL_ACTION(group, control, disableRelated) */
    uintptr_t native_play_sound;      /* the HUD/sound play native, for nav feedback */

    /* ---- Game notifications (optional; the game's own HUD manager) ---------------------------------- */
    uintptr_t hud_manager_ptr;   /* *address of the HUD-manager singleton (NULL until the HUD is up) */
    uintptr_t hud_help;          /* help-text method */
    uintptr_t hud_feed;          /* feed / ticker method */
    uintptr_t hud_big_message;   /* centre big-message method */

    /* ---- Hook sites (installed by the loader with the detour engine) -------------------------------- */
    uintptr_t pad_got_slot;      /* GOT entry for scePadReadState; swapped to the pad hook thunk */
    uintptr_t tick_callsite;     /* a `call rel32` inside a once-per-frame native; detoured to the tick thunk */
    uintptr_t tick_return;       /* where the tick trampoline jumps back to (callsite + 5, or the callee) */
    uintptr_t flip_hook_slot;    /* the HUD "acquire"/present callback slot, if the draw path needs a flip tick */
} shvi_ps5_game_profile;

/* Layout of the shared control page the loader allocates in the game (the kernel places it
 * and the loader passes the address to the runtime). The loader fills `magic`, `profile`, and
 * the entry thunks; the in-game hooks read them. Kept POD and fixed-size on purpose. */
typedef struct shvi_ps5_control_page {
    uint64_t magic;                   /* SHVI_PS5_CTRL_MAGIC once installed */
    uint64_t image_base;              /* base the mod image was mapped at */
    uint64_t runtime_start;           /* &shvi_ps5_runtime_start in the image */
    uint64_t runtime_frame;           /* &shvi_ps5_runtime_frame */
    uint64_t runtime_pad;             /* &shvi_ps5_runtime_pad */
    uint64_t runtime_draw_scaleform;  /* &shvi_ps5_runtime_draw_scaleform (the GFx backend entry) */
    shvi_ps5_game_profile profile;    /* the resolved game addresses above */
} shvi_ps5_control_page;

#ifdef __cplusplus
}
#endif
#endif /* SHVI_PS5_GAME_PROFILE_H */
