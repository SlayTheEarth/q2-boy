// SPDX-License-Identifier: GPL-2.0-or-later
// Run only against disposable copies of fixture data.
static int upgrade_test(const char *path) {
#define CHECK(x)                                                                                                  \
    do {                                                                                                          \
        if (!(x)) {                                                                                               \
            fprintf(stderr, "FAIL %d %s\n", __LINE__, #x);                                                        \
            return 99;                                                                                            \
        }                                                                                                         \
    } while (0)
    char p[PATH_CAP];
    bool was_audio2;
    char manifest[PATH_CAP], text[512];
    CHECK(enable_manifest_audio(false, &was_audio2) && was_audio2);
    CHECK(enable_manifest_audio(true, &was_audio2) && !was_audio2);
    CHECK(join_path(manifest, app_dir, "q2app") && read_text(manifest, text, sizeof text) &&
          strstr(text, "relocatable=1"));
    library_migrate(&data_paths);
    scan_roms();
    set_screen(BROWSER_OPTIONS);
    activate_menu(SORT_COUNT + 2);
    CHECK(screen == ITCH_SEARCH && local_search);
    // Three taps of abc enter c. Another group starts a separate letter.
    activate_menu(1); activate_menu(1); activate_menu(1);
    activate_menu(6); activate_menu(6); activate_menu(6);
    CHECK(!strcmp(itch_query_draft,"co"));
    activate_menu(11);
    CHECK(screen == LOCAL_RESULTS && match_count == 5);
    go_back();
    activate_menu(15);
    activate_menu(10); activate_menu(10); // x
    activate_menu(11);
    CHECK(screen == LOCAL_RESULTS && !match_count);
    go_back();
    strcpy(itch_query_draft, "");
    activate_menu(11);
    CHECK(screen == LOCAL_RESULTS && match_count == 6);
    draw_ui();
    activate_menu(ROWS + 1);
    CHECK(local_offset == 5);
    go_back();
    go_back();
    CHECK(!local_search);
    CHECK(load_rom(path));
    CHECK(!saved_ram.blocked && !saved_rtc.blocked);
    CHECK(latest_state() == 0);
    CHECK(!auto_exists() && !undo_bytes);
    close_rom();
    CHECK(load_rom(path));
    for (int i = 0; i < 10; i++) {
        CHECK(state_io(LOAD, i));
        core->run();
        CHECK(undo_load() && !undo_bytes);
    }
    CHECK(state_io(LOAD, 1));
    core->run();
    CHECK(extra(p, "slot02.rgb") && !access(p, F_OK));
    slot = 1;
    set_screen(STATES);
    draw_ui();
    played_frame = true;
    played_ns = 12345678901ull;
    auto_save();
    record_time();
    CHECK(auto_exists());
    profile_toggle();
    CHECK(game_profile);
    fast_rate = 3;
    scaling = CROP;
    physical_map[0] = KEY(A);
    store_controls();
    CHECK(extra(p, "game.cfg") && !access(p, F_OK));
    finish_rom(false);
    CHECK(!game_profile && !undo_bytes);
    CHECK(load_rom(path));
    CHECK(game_profile && fast_rate == 3 && scaling == CROP && physical_map[0] == KEY(A));
    CHECK(played_ns == 12345678901ull);
    CHECK(auto_load() && undo_load());
    profile_toggle();
    CHECK(!game_profile);
    CHECK(auto_path(p));
    FILE *fp = fopen(p, "rb+");
    CHECK(fp);
    int byte = fgetc(fp);
    rewind(fp);
    fputc(byte ^ 1, fp);
    fclose(fp);
    CHECK(!auto_load());
    CHECK(file_write(p, "bad", 3) && !auto_load());
    CHECK(extra(p, "sample") && file_write(p, "one", 3));
    char copy[PATH_CAP], data[3];
    CHECK(extra(copy, "original.sample") && !mkdir(copy, 0755));
    CHECK(!protected_write(p, ".sample", "two", 3) && exact_read(p, data, 3) && !memcmp(data, "one", 3));
    CHECK(!rmdir(copy) && protected_write(p, ".sample", "two", 3) && protected_write(p, ".sample", "end", 3));
    CHECK(exact_read(copy, data, 3) && !memcmp(data, "one", 3));
    CHECK(extra(copy, "previous.sample") && exact_read(copy, data, 3) && !memcmp(data, "two", 3));
    finish_rom(false);
    // Invalid replacement only in a separate, temporary ROM namespace.
    char fault[PATH_CAP], base[PATH_CAP], bad[PATH_CAP], sample[3];
    const char *ext = strrchr(path, '.');
    snprintf(fault, sizeof fault, "%s/invalid%s", data_dir, ext);
    if (active_system == SYSTEM_GBA) {
        CHECK(!link(path, fault));
        CHECK(join_path(base, data_paths.system_saves[active_system], "invalid.gba"));
        CHECK(file_path(bad, sizeof bad, base, ".srm") && file_write(bad, "bad", 3));
        CHECK(!load_rom(fault) && !running);
        CHECK(exact_read(bad, sample, 3) && !memcmp(sample, "bad", 3));
        CHECK(!unlink(bad) && !unlink(fault));
    }
    puts("PASS upgrade");
    return 0;
#undef CHECK
}
