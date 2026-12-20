// SPDX-License-Identifier: GPL-2.0-or-later
// All new per-ROM data lives outside the original save namespace.
static char session_dir[PATH_CAP];
static uint64_t played_ns, tick_ns;
static bool played_frame;
static int pending_preview = -1;
static void *undo_bytes;
static size_t undo_size;
static int undo_slot;
static bool dir_ok(const char *p) {
    struct stat64 st;
    return !mkdir(p, 0755) || (!lstat64(p, &st) && S_ISDIR(st.st_mode));
}
static bool extra(char *p, const char *leaf) { return session_dir[0] && join_path(p, session_dir, leaf); }
static bool exact_read(const char *p, void *dst, size_t n) {
    FILE *f = fopen(p, "rb");
    if (!f)
        return false;
    bool ok = fread(dst, 1, n, f) == n && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    return ok;
}
static void start_session(const char *name) {
    char root[PATH_CAP], sys[PATH_CAP], p[PATH_CAP];
    played_frame = false;
    pending_preview = -1;
    tick_ns = played_ns = 0;
    session_dir[0] = 0;
    if (!join_path(root, data_dir, "Progress") || !dir_ok(root) ||
        !join_path(sys, root, system_short[active_system]) || !dir_ok(sys) || !join_path(session_dir, sys, name) ||
        !dir_ok(session_dir)) {
        session_dir[0] = 0;
        status("Progress folder unavailable");
        return;
    }
    if (extra(p, "time.ns") && !exact_read(p, &played_ns, sizeof played_ns))
        played_ns = 0;
    global_scale = scaling;
    global_rate = fast_rate;
    global_filter = video_filter;
    if (extra(p, "game.cfg") && !access(p, F_OK)) {
        int volume = local_volume, resume = resume_latest, quit = quit_off;
        custom_profile = control_profiles[active_system];
        read_config(p, &custom_profile, true);
        local_volume = volume;
        platform_audio_attenuation(volume);
        resume_latest = resume;
        quit_off = quit;
        game_profile = true;
        memcpy(buttons, custom_profile.overlays, sizeof buttons);
        memcpy(physical_map, custom_profile.physical, sizeof physical_map);
    }
}
static void profile_toggle(void) {
    char p[PATH_CAP];
    if (!extra(p, "game.cfg")) {
        status("Profile unavailable");
        return;
    }
    if (game_profile) {
        if (unlink(p)) {
            status("Cannot remove profile");
            return;
        }
        game_profile = false;
        scaling = global_scale;
        fast_rate = global_rate;
        video_filter = global_filter;
        activate_controls(active_system);
    } else {
        global_scale = scaling;
        global_rate = fast_rate;
        global_filter = video_filter;
        memcpy(custom_profile.overlays, buttons, sizeof buttons);
        memcpy(custom_profile.physical, physical_map, sizeof physical_map);
        if (!write_config(p, &custom_profile)) {
            status("Cannot save profile");
            return;
        }
        game_profile = true;
    }
    core_options_changed = true;
}
static void record_time(void) {
    char p[PATH_CAP];
    if (played_frame && extra(p, "time.ns"))
        file_write(p, &played_ns, sizeof played_ns);
}
// Preserve the first version and one rolling copy before replacing a file.
// A full card or unreadable source must never fall through to an overwrite.
static bool protected_write(const char *path, const char *key, const void *data, size_t n) {
    struct stat64 st;
    if (lstat64(path, &st))
        return errno == ENOENT && file_write(path, data, n);
    if (!S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > 32 * 1024 * 1024)
        return false;
    char leaf[64], backup[PATH_CAP];
    size_t old = st.st_size;
    void *bytes = malloc(old);
    bool ok = bytes && exact_read(path, bytes, old);
    snprintf(leaf, sizeof leaf, "original%s", key);
    if (ok)
        ok = extra(backup, leaf);
    if (ok && lstat64(backup, &st))
        ok = errno == ENOENT && file_write(backup, bytes, old);
    else if (ok)
        ok = S_ISREG(st.st_mode) && st.st_size > 0;
    snprintf(leaf, sizeof leaf, "previous%s", key);
    if (ok)
        ok = extra(backup, leaf) && file_write(backup, bytes, old);
    free(bytes);
    return ok && file_write(path, data, n);
}
// Detect incomplete or damaged automatic snapshots before calling a core.
static uint32_t check_bytes(const unsigned char *data, size_t n) {
    uint32_t value = 2166136261u;
    while (n--)
        value = (value ^ *data++) * 16777619u;
    return value;
}
static bool auto_path(char *p) { return extra(p, "resume.bin"); }
static bool auto_exists(void) {
    char p[PATH_CAP];
    struct stat64 st;
    return auto_path(p) && !stat64(p, &st) && st.st_size > 0 && (uint64_t)st.st_size == core->serialize_size() + 4;
}
static bool auto_save(void) {
    if (!played_frame)
        return true;
    char p[PATH_CAP];
    size_t n = core->serialize_size();
    unsigned char *buf = n && n <= 32 * 1024 * 1024 ? calloc(1, n + 4) : NULL;
    bool ok = buf && auto_path(p) && core->serialize(buf, n);
    if (ok) {
        uint32_t sum = check_bytes(buf, n);
        memcpy(buf + n, &sum, 4);
        ok = protected_write(p, ".resume", buf, n + 4);
    }
    if (!ok) {
        status("Auto save failed");
        fprintf(stderr, "Auto save failed for %s\n", active_rom);
    }
    free(buf);
    return ok;
}
static bool load_with_undo(const void *data, size_t n) {
    void *prior = malloc(n);
    if (!prior || !core->serialize(prior, n)) {
        free(prior);
        return false;
    }
    if (!core->unserialize(data, n)) {
        if (!core->unserialize(prior, n))
            fprintf(stderr, "State rollback failed\n");
        free(prior);
        return false;
    }
    free(undo_bytes);
    pending_preview = -1;
    undo_bytes = prior;
    undo_size = n;
    undo_slot = slot;
    return true;
}
static bool auto_load(void) {
    char p[PATH_CAP];
    size_t n = core->serialize_size();
    unsigned char *data = n && n <= 32 * 1024 * 1024 ? malloc(n + 4) : NULL;
    bool ok = data && auto_path(p) && exact_read(p, data, n + 4);
    uint32_t sum;
    if (ok) {
        memcpy(&sum, data + n, 4);
        ok = sum == check_bytes(data, n) && load_with_undo(data, n);
    }
    free(data);
    return ok;
}
static bool undo_load(void) {
    if (!undo_bytes || undo_size != core->serialize_size() || !core->unserialize(undo_bytes, undo_size))
        return false;
    pending_preview = -1;
    free(undo_bytes);
    undo_bytes = NULL;
    slot = undo_slot;
    return true;
}
typedef struct {
    int64_t stamp, bytes;
    uint32_t pixels[68][96];
} Preview;
static void preview(int number, bool saving) {
    char p[PATH_CAP], leaf[32];
    struct stat64 st;
    snprintf(leaf, sizeof leaf, "slot%02d.rgb", number + 1);
    if (!extra(p, leaf) || !state_stat(number, &st))
        return;
    static Preview shot;
    if (saving) {
        unlink(p);
        if (!have_frame || !cart_width || !cart_height || cart_width > CART_WIDTH || cart_height > CART_HEIGHT)
            return;
        shot.stamp = st.st_mtime;
        shot.bytes = st.st_size;
        for (unsigned y = 0; y < 68; y++)
            for (unsigned x = 0; x < 96; x++)
                shot.pixels[y][x] = cart[(y * cart_height / 68) * cart_width + x * cart_width / 96];
        file_write(p, &shot, sizeof shot);
    } else if (exact_read(p, &shot, sizeof shot) && shot.stamp == st.st_mtime && shot.bytes == st.st_size) {
        for (int y = 0; y < 68; y++)
            memcpy(canvas + (y + 14) * WIDTH + 264, shot.pixels[y], sizeof shot.pixels[y]);
    }
}
