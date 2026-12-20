// SPDX-License-Identifier: GPL-2.0-or-later
static bool local_search, auto_art;
static int *matches, match_count, local_offset;
static ItchJob art_job;
static char art_last[PATH_CAP];
static void search_roms(void) {
    free(matches);
    matches = rom_count ? malloc(sizeof(int) * rom_count) : NULL;
    match_count = local_offset = 0;
    if (rom_count && !matches) {
        status("Search out of memory");
        return;
    }
    const char *term = itch_query_draft + strspn(itch_query_draft, " ");
    for (int i = 0; i < rom_count; i++)
        if (strcasestr(roms[i].name, term))
            matches[match_count++] = i;
    set_screen(LOCAL_RESULTS);
    if (!match_count)
        menu_focus = ROWS + 2;
}
static bool has_art(const char *dir, const char *name) {
    const char *ext[] = {".png", ".jpg", ".jpeg", ".PNG", ".JPG", ".JPEG"};
    const char *dot = strrchr(name, '.');
    if (!dot)
        return true;
    for (int i = 0; i < 6; i++) {
        char p[PATH_CAP];
        int n = snprintf(p, sizeof p, "%s/%.*s%s", dir, (int)(dot - name), name, ext[i]);
        if (n < 0 || n >= PATH_CAP || !access(p, F_OK))
            return true;
    }
    return false;
}
static uint64_t update_art(uint64_t now) {
    bool ok;
    if (art_job.pid) {
        if (!itch_finished(&art_job, &ok))
            return now + 200000000ull;
        if (ok) {
            cover_clear();
            dirty = 1;
        }
    }
    if (!auto_art || screen != BROWSER || !shelf_has_games(shelf) || itch_job.pid)
        return UINT64_MAX;
    if (now < title_since + 1400000000ull)
        return title_since + 1400000000ull;
    const Rom *rom = shelf_rom(shelf, shelf->selected);
    char path[PATH_CAP], helper[PATH_CAP];
    if (!join_path(path, rom_directory(rom), rom->name) || !strcmp(path, art_last))
        return UINT64_MAX;
    strcpy(art_last, path);
    if (has_art(rom_directory(rom), rom->name) || has_art(data_paths.roms, rom->name) ||
        !join_path(helper, app_dir, "q2-boy-itch"))
        return UINT64_MAX;
    char *args[] = {helper, "boxart", (char *)system_short[rom->system], path, NULL};
    return itch_start(&art_job, helper, args) ? now + 200000000ull : UINT64_MAX;
}
