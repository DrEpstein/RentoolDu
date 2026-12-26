#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include <locale.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define MNT_DIR "/mnt/gentoo"
#define LOG_FILE "/tmp/rentooldu.log"
#define MIRROR_BASE "https://distfiles.gentoo.org/releases/amd64/autobuilds"

typedef struct {
    char *name;
    char *desc;
    int selected;
} Item;

typedef struct {
    Item *data;
    size_t len;
    size_t cap;
} ItemList;

typedef struct {
    char disk[64];
    char root_part[64];
    char boot_part[64];
    char swap_part[64];
    char root_fs[32];
    char boot_fs[32];
    char init[32];
    char stage_url[512];
    char timezone[128];
    char hostname[128];
    char username[128];
    char cflags[256];
    char makeopts[64];
    char video_cards[256];
    char input_devices[128];
    char l10n[128];
    char accept_license[64];
    char use_manual[1024];
    char de_wm[64];
    char dm[64];
    char kernel_mode[32];
    char bootloader[32];
    int uefi;
    ItemList use_flags;
} Config;

static Config cfg;

static void list_init(ItemList *l) {
    l->data = NULL;
    l->len = 0;
    l->cap = 0;
}

static void list_free(ItemList *l) {
    for (size_t i = 0; i < l->len; i++) {
        free(l->data[i].name);
        free(l->data[i].desc);
    }
    free(l->data);
    l->data = NULL;
    l->len = 0;
    l->cap = 0;
}

static void list_push(ItemList *l, const char *name, const char *desc, int sel) {
    if (l->len == l->cap) {
        size_t ncap = l->cap ? l->cap * 2 : 128;
        Item *nd = realloc(l->data, ncap * sizeof(Item));
        if (!nd) return;
        l->data = nd;
        l->cap = ncap;
    }
    l->data[l->len].name = strdup(name ? name : "");
    l->data[l->len].desc = strdup(desc ? desc : "");
    l->data[l->len].selected = sel;
    l->len++;
}

static void trim_nl(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
}

static int file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static void init_defaults(void) {
    memset(&cfg, 0, sizeof(cfg));
    strcpy(cfg.root_fs, "ext4");
    strcpy(cfg.boot_fs, "vfat");
    strcpy(cfg.init, "openrc");
    strcpy(cfg.timezone, "Europe/Warsaw");
    strcpy(cfg.hostname, "gentoo-box");
    strcpy(cfg.cflags, "-O2 -pipe -march=native");
    long ncpu = sysconf(_SC_NPROCESSORS_ONLN);
    if (ncpu < 1) ncpu = 1;
    snprintf(cfg.makeopts, sizeof(cfg.makeopts), "-j%ld", ncpu);
    strcpy(cfg.input_devices, "libinput");
    strcpy(cfg.l10n, "en ru");
    strcpy(cfg.accept_license, "*");
    strcpy(cfg.de_wm, "none");
    strcpy(cfg.dm, "none");
    strcpy(cfg.kernel_mode, "sources");
    strcpy(cfg.bootloader, "grub");
    cfg.uefi = file_exists("/sys/firmware/efi/efivars") ? 1 : 0;
    list_init(&cfg.use_flags);
}

static void draw_header(const char *subtitle) {
    int cols = getmaxx(stdscr);
    attron(A_REVERSE | A_BOLD);
    mvhline(0, 0, ' ', cols);
    mvprintw(0, 2, "RentoolDu 0.20-alpha | The Gentoo Installer | UEFI: %s", cfg.uefi ? "YES" : "NO");
    attroff(A_REVERSE | A_BOLD);
    mvhline(1, 0, ' ', cols);
    attron(A_BOLD);
    mvprintw(1, 2, "%s", subtitle);
    attroff(A_BOLD);
}

static void ui_msg(const char *title, const char *text) {
    clear();
    draw_header(title);
    mvprintw(4, 2, "%s", text);
    mvprintw(LINES - 2, 2, "Press any key...");
    refresh();
    getch();
}

static int ui_yesno(const char *title, const char *text) {
    clear();
    draw_header(title);
    mvprintw(4, 2, "%s", text);
    mvprintw(LINES - 2, 2, "[y] Yes  [n] No");
    refresh();
    while (1) {
        int ch = getch();
        if (ch == 'y' || ch == 'Y') return 1;
        if (ch == 'n' || ch == 'N' || ch == 27) return 0;
    }
}

static void ui_input(const char *title, const char *prompt, char *buf, size_t max_len) {
    clear();
    draw_header(title);
    mvprintw(4, 2, "%s", prompt);
    mvprintw(6, 2, "> ");
    echo();
    curs_set(1);
    char tmp[1024];
    memset(tmp, 0, sizeof(tmp));
    mvgetnstr(6, 4, tmp, (int)(sizeof(tmp) - 1));
    noecho();
    curs_set(0);
    if (tmp[0] != '\0') {
        snprintf(buf, max_len, "%s", tmp);
    }
}

static int ui_menu(const char *title, const ItemList *list, const char *hint) {
    if (list->len == 0) {
        ui_msg(title, "List is empty.");
        return -1;
    }
    int cur = 0;
    int top = 0;
    int ch;

    while (1) {
        int max_rows = LINES - 5;
        if (max_rows < 3) max_rows = 3;

        if (cur < top) top = cur;
        if (cur >= top + max_rows) top = cur - max_rows + 1;

        erase();
        draw_header(title);

        for (int r = 0; r < max_rows; r++) {
            size_t idx = (size_t)(top + r);
            if (idx >= list->len) break;
            if ((int)idx == cur) attron(A_REVERSE);
            mvprintw(3 + r, 2, "%-28.28s  %-*.*s",
                     list->data[idx].name,
                     COLS - 35 > 10 ? COLS - 35 : 10,
                     COLS - 35 > 10 ? COLS - 35 : 10,
                     list->data[idx].desc);
            if ((int)idx == cur) attroff(A_REVERSE);
        }

        mvprintw(LINES - 1, 2, "%s | %d/%zu",
                 hint ? hint : "Up/Down/PgUp/PgDn — navigate | Enter — select | q/Esc — back",
                 cur + 1, list->len);
        refresh();

        ch = getch();
        if (ch == KEY_UP || ch == 'k') {
            if (cur > 0) cur--;
        } else if (ch == KEY_DOWN || ch == 'j') {
            if (cur + 1 < (int)list->len) cur++;
        } else if (ch == KEY_PPAGE) {
            cur -= max_rows;
            if (cur < 0) cur = 0;
        } else if (ch == KEY_NPAGE) {
            cur += max_rows;
            if (cur >= (int)list->len) cur = (int)list->len - 1;
        } else if (ch == '\n' || ch == KEY_ENTER) {
            return cur;
        } else if (ch == 'q' || ch == 27) {
            return -1;
        }
    }
}

static void ui_checklist(const char *title, ItemList *list) {
    if (list->len == 0) {
        ui_msg(title, "List is empty.");
        return;
    }
    int cur = 0;
    int top = 0;
    int ch;

    while (1) {
        int max_rows = LINES - 5;
        if (max_rows < 3) max_rows = 3;

        if (cur < top) top = cur;
        if (cur >= top + max_rows) top = cur - max_rows + 1;

        erase();
        draw_header(title);

        for (int r = 0; r < max_rows; r++) {
            size_t idx = (size_t)(top + r);
            if (idx >= list->len) break;
            if ((int)idx == cur) attron(A_REVERSE);
            mvprintw(3 + r, 2, "[%c] %-24.24s  %-*.*s",
                     list->data[idx].selected ? 'X' : ' ',
                     list->data[idx].name,
                     COLS - 35 > 10 ? COLS - 35 : 10,
                     COLS - 35 > 10 ? COLS - 35 : 10,
                     list->data[idx].desc);
            if ((int)idx == cur) attroff(A_REVERSE);
        }

        mvprintw(LINES - 1, 2, "Space — toggle | Enter/q — done | PgUp/PgDn — scroll | %d/%zu",
                 cur + 1, list->len);
        refresh();

        ch = getch();
        if (ch == KEY_UP || ch == 'k') {
            if (cur > 0) cur--;
        } else if (ch == KEY_DOWN || ch == 'j') {
            if (cur + 1 < (int)list->len) cur++;
        } else if (ch == KEY_PPAGE) {
            cur -= max_rows;
            if (cur < 0) cur = 0;
        } else if (ch == KEY_NPAGE) {
            cur += max_rows;
            if (cur >= (int)list->len) cur = (int)list->len - 1;
        } else if (ch == ' ') {
            list->data[cur].selected = !list->data[cur].selected;
        } else if (ch == '\n' || ch == KEY_ENTER || ch == 'q' || ch == 27) {
            return;
        }
    }
}

static int run_external(const char *cmd) {
    def_prog_mode();
    endwin();
    int rc = system(cmd);
    reset_prog_mode();
    refresh();
    return rc;
}

static int run_logged(const char *cmd) {
    char buf[2048];
    snprintf(buf, sizeof(buf), "%s >> %s 2>&1", cmd, LOG_FILE);
    return system(buf);
}

static void detect_fs(const char *part, const char *chosen, char *out, size_t max_len) {
    if (strcmp(chosen, "none") != 0) {
        snprintf(out, max_len, "%s", chosen);
        return;
    }
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "blkid -s TYPE -o value %s 2>/dev/null", part);
    out[0] = '\0';
    FILE *fp = popen(cmd, "r");
    if (fp) {
        if (fgets(out, (int)max_len, fp)) trim_nl(out);
        pclose(fp);
    }
    if (!out[0]) snprintf(out, max_len, "auto");
}

static int format_part(const char *fs, const char *part) {
    const char *mk = NULL;
    if (strcmp(fs, "ext4") == 0) mk = "mkfs.ext4 -F";
    else if (strcmp(fs, "ext2") == 0) mk = "mkfs.ext2 -F";
    else if (strcmp(fs, "xfs") == 0) mk = "mkfs.xfs -f";
    else if (strcmp(fs, "btrfs") == 0) mk = "mkfs.btrfs -f";
    else if (strcmp(fs, "f2fs") == 0) mk = "mkfs.f2fs -f";
    else if (strcmp(fs, "jfs") == 0) mk = "mkfs.jfs -q";
    else if (strcmp(fs, "vfat") == 0) mk = "mkfs.vfat -F32";
    if (!mk) return 0;
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "%s %s", mk, part);
    return run_logged(cmd);
}

static void menu_disks(void) {
    ItemList disks;
    list_init(&disks);

    FILE *fp = popen("lsblk -d -n -o NAME,SIZE,MODEL 2>/dev/null", "r");
    if (fp) {
        char line[512];
        while (fgets(line, sizeof(line), fp)) {
            trim_nl(line);
            char name[64] = {0}, size[64] = {0}, model[256] = {0};
            if (sscanf(line, "%63s %63s %255[^\n]", name, size, model) >= 1) {
                if (strncmp(name, "loop", 4) == 0 || strncmp(name, "sr", 2) == 0 || strncmp(name, "zram", 4) == 0)
                    continue;
                char path[128], desc[322];
                snprintf(path, sizeof(path), "/dev/%s", name);
                snprintf(desc, sizeof(desc), "%s %s", size, model);
                list_push(&disks, path, desc, 0);
            }
        }
        pclose(fp);
    }

    int idx = ui_menu("Select disk for cfdisk", &disks, NULL);
    if (idx < 0) {
        list_free(&disks);
        return;
    }
    snprintf(cfg.disk, sizeof(cfg.disk), "%s", disks.data[idx].name);
    list_free(&disks);

    if (ui_yesno("cfdisk", "Open cfdisk on the selected disk?")) {
        char cmd[256];
        snprintf(cmd, sizeof(cmd), "cfdisk %s", cfg.disk);
        run_external(cmd);
    }

    ItemList parts;
    list_init(&parts);
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "lsblk -l -n -o NAME,SIZE,FSTYPE %s 2>/dev/null | tail -n +2", cfg.disk);
    fp = popen(cmd, "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            trim_nl(line);
            char name[64] = {0}, size[64] = {0}, fs[64] = "raw";
            if (sscanf(line, "%63s %63s %63s", name, size, fs) >= 1) {
                char path[128], desc[160];
                snprintf(path, sizeof(path), "/dev/%s", name);
                snprintf(desc, sizeof(desc), "%s [FS: %s]", size, fs);
                list_push(&parts, path, desc, 0);
            }
        }
        pclose(fp);
    }

    if (parts.len == 0) {
        ui_msg("Partitions", "No partitions on disk. You need to create them in cfdisk.");
        list_free(&parts);
        return;
    }

    cfg.root_part[0] = '\0';
    cfg.boot_part[0] = '\0';
    cfg.swap_part[0] = '\0';
    strcpy(cfg.root_fs, "ext4");
    strcpy(cfg.boot_fs, "vfat");

    idx = ui_menu("Select ROOT (/) partition", &parts, NULL);
    if (idx >= 0) snprintf(cfg.root_part, sizeof(cfg.root_part), "%s", parts.data[idx].name);
    else { list_free(&parts); return; }

    ItemList fses;
    list_init(&fses);
    list_push(&fses, "ext4",     "JournalingFS", 0);
    list_push(&fses, "xfs",      "FastFS", 0);
    list_push(&fses, "btrfs",    "SnapshotsFS", 0);
    list_push(&fses, "f2fs",     "Flash Memory FS", 0);
    list_push(&fses, "jfs",      "LightFS", 0);
    list_push(&fses, "none",     "Do not format", 0);

    idx = ui_menu("Filesystem for ROOT", &fses, NULL);
    if (idx >= 0) snprintf(cfg.root_fs, sizeof(cfg.root_fs), "%s", fses.data[idx].name);
    list_free(&fses);

    if (ui_yesno("Boot / ESP", "Specify a separate /boot or EFI partition?")) {
        idx = ui_menu("Select BOOT / ESP partition", &parts, NULL);
        if (idx >= 0) {
            snprintf(cfg.boot_part, sizeof(cfg.boot_part), "%s", parts.data[idx].name);
            ItemList bfses;
            list_init(&bfses);
            list_push(&bfses, "vfat", "FAT32 (required for UEFI)", 0);
            list_push(&bfses, "ext4", "EXT4 (BIOS /boot)", 0);
            list_push(&bfses, "ext2", "EXT2", 0);
            list_push(&bfses, "none", "Do not format", 0);
            int bi = ui_menu("FS for BOOT", &bfses, NULL);
            if (bi >= 0) snprintf(cfg.boot_fs, sizeof(cfg.boot_fs), "%s", bfses.data[bi].name);
            list_free(&bfses);
        }
    }

    if (ui_yesno("Swap", "Specify a swap partition?")) {
        idx = ui_menu("Select SWAP partition", &parts, NULL);
        if (idx >= 0) snprintf(cfg.swap_part, sizeof(cfg.swap_part), "%s", parts.data[idx].name);
    }

    list_free(&parts);

    if ((cfg.boot_part[0] && strcmp(cfg.boot_part, cfg.root_part) == 0) ||
        (cfg.swap_part[0] && (strcmp(cfg.swap_part, cfg.root_part) == 0 ||
                              strcmp(cfg.swap_part, cfg.boot_part) == 0))) {
        ui_msg("Error", "One partition selected twice. Nothing was touched.");
        cfg.root_part[0] = cfg.boot_part[0] = cfg.swap_part[0] = '\0';
        return;
    }

    char plan[512];
    snprintf(plan, sizeof(plan),
             "ROOT %s: mkfs %s\n  BOOT %s: mkfs %s\n  SWAP %s: mkswap\n\n  'none' keeps data. Proceed and mount?",
             cfg.root_part, cfg.root_fs,
             cfg.boot_part[0] ? cfg.boot_part : "-", cfg.boot_part[0] ? cfg.boot_fs : "-",
             cfg.swap_part[0] ? cfg.swap_part : "-");
    if (!ui_yesno("ERASES DATA", plan)) return;

    run_logged("mkdir -p " MNT_DIR);
    char mcmd[256];
    if (format_part(cfg.root_fs, cfg.root_part) != 0) {
        ui_msg("Error", "mkfs error on ROOT. Log in " LOG_FILE);
        return;
    }
    snprintf(mcmd, sizeof(mcmd), "mount %s %s", cfg.root_part, MNT_DIR);
    if (run_logged(mcmd) != 0) {
        ui_msg("Error", "Failed to mount ROOT.");
        return;
    }
    if (cfg.boot_part[0]) {
        const char *bmp = cfg.uefi ? MNT_DIR "/boot/efi" : MNT_DIR "/boot";
        snprintf(mcmd, sizeof(mcmd), "mkdir -p %s && mount %s %s", bmp, cfg.boot_part, bmp);
        if (format_part(cfg.boot_fs, cfg.boot_part) != 0 || run_logged(mcmd) != 0) {
            ui_msg("Error", "Failed to prepare BOOT. Log in " LOG_FILE);
            return;
        }
    }
    if (cfg.swap_part[0]) {
        snprintf(mcmd, sizeof(mcmd), "mkswap %s && swapon %s", cfg.swap_part, cfg.swap_part);
        if (run_logged(mcmd) != 0) {
            ui_msg("Error", "Failed to enable swap. Log in " LOG_FILE);
            return;
        }
    }
    ui_msg("Done", "Partitions mounted to /mnt/gentoo.");
}

static void menu_stage3(void) {
    ItemList inits;
    list_init(&inits);
    list_push(&inits, "openrc",          "OpenRC", 0);
    list_push(&inits, "systemd",         "systemd (you're adopted, didn't mom tell you?)", 0);
    list_push(&inits, "musl",            "musl + OpenRC", 0);
    list_push(&inits, "hardened-openrc", "Hardened + OpenRC", 0);
    list_push(&inits, "desktop-openrc",  "Desktop profile (OpenRC)", 0);
    list_push(&inits, "desktop-systemd", "Desktop profile (systemd)", 0);

    int idx = ui_menu("Select Init / Stage3 profile", &inits, NULL);
    if (idx < 0) {
        list_free(&inits);
        return;
    }
    snprintf(cfg.init, sizeof(cfg.init), "%s", inits.data[idx].name);
    list_free(&inits);

    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "curl -fsSL %s/latest-stage3-amd64-%s.txt 2>/dev/null | grep -E '^[0-9]{8}T' | awk '{print $1}' | head -n 1",
             MIRROR_BASE, cfg.init);
    FILE *fp = popen(cmd, "r");
    char path[256] = {0};
    cfg.stage_url[0] = '\0';
    if (fp) {
        if (fgets(path, sizeof(path), fp)) trim_nl(path);
        pclose(fp);
    }

    if (path[0]) {
        snprintf(cfg.stage_url, sizeof(cfg.stage_url), "%s/%s", MIRROR_BASE, path);
    } else {
        ui_input("Manual Stage3 URL", "Failed to fetch latest-*.txt. Enter direct URL:", cfg.stage_url, sizeof(cfg.stage_url));
    }

    if (strchr(cfg.stage_url, '\'')) {
        ui_msg("Stage3", "Bad URL.");
        cfg.stage_url[0] = '\0';
        return;
    }
    if (system("mountpoint -q " MNT_DIR) != 0) {
        ui_msg("Stage3", "/mnt/gentoo is not mounted. Would unpack into RAM.");
        return;
    }

    if (cfg.stage_url[0] && ui_yesno("Stage3", cfg.stage_url)) {
        char dl_cmd[1024];
        snprintf(dl_cmd, sizeof(dl_cmd),
                 "mkdir -p %s && cd %s && rm -f stage3-*.tar.* && curl -fL -O '%s' && tar xpvf stage3-*.tar.* --xattrs-include='*.*' --numeric-owner && rm -f stage3-*.tar.*",
                 MNT_DIR, MNT_DIR, cfg.stage_url);
        if (run_external(dl_cmd) == 0) {
            ui_msg("Stage3", "Extraction complete.");
        } else {
            ui_msg("Stage3", "Download or extraction error.");
        }
    }
}

static void scan_zoneinfo(const char *base, const char *rel, ItemList *out) {
    char path[512];
    if (rel[0]) snprintf(path, sizeof(path), "%s/%s", base, rel);
    else snprintf(path, sizeof(path), "%s", base);

    DIR *d = opendir(path);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.') continue;
        if (strcmp(de->d_name, "posix") == 0 || strcmp(de->d_name, "right") == 0 ||
            strcmp(de->d_name, "Factory") == 0) continue;
        if (strstr(de->d_name, ".tab") || strstr(de->d_name, ".list")) continue;

        char full[1024], nrel[512];
        snprintf(full, sizeof(full), "%s/%s", path, de->d_name);
        if (rel[0]) snprintf(nrel, sizeof(nrel), "%s/%s", rel, de->d_name);
        else snprintf(nrel, sizeof(nrel), "%s", de->d_name);

        struct stat st;
        if (stat(full, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                scan_zoneinfo(base, nrel, out);
            } else if (S_ISREG(st.st_mode)) {
                list_push(out, nrel, "", 0);
            }
        }
    }
    closedir(d);
}

static int item_cmp(const void *a, const void *b) {
    return strcmp(((const Item *)a)->name, ((const Item *)b)->name);
}

static int name_ok(const char *s) {
    if (s[0] == '-') return 0;
    return s[strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")] == '\0';
}

static void menu_system(void) {
    ItemList zones;
    list_init(&zones);
    scan_zoneinfo("/usr/share/zoneinfo", "", &zones);
    if (zones.len > 0) {
        qsort(zones.data, zones.len, sizeof(Item), item_cmp);
        int idx = ui_menu("Timezone", &zones, NULL);
        if (idx >= 0) snprintf(cfg.timezone, sizeof(cfg.timezone), "%s", zones.data[idx].name);
    }
    list_free(&zones);

    ui_input("Hostname", "Hostname:", cfg.hostname, sizeof(cfg.hostname));
    ui_input("User", "Regular username (empty — root only):", cfg.username, sizeof(cfg.username));
    if (!name_ok(cfg.hostname)) {
        ui_msg("Hostname", "Only A-Z a-z 0-9 _ - allowed. Reset to default.");
        strcpy(cfg.hostname, "gentoo-box");
    }
    if (!name_ok(cfg.username)) {
        ui_msg("User", "Only A-Z a-z 0-9 _ - allowed. User cleared.");
        cfg.username[0] = '\0';
    }
}

static void load_use_file(const char *path, ItemList *out) {
    FILE *fp = fopen(path, "r");
    if (!fp) return;
    char line[1024];
    while (fgets(line, sizeof(line), fp)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        trim_nl(line);
        char *sep = strstr(line, " - ");
        if (!sep) continue;
        *sep = '\0';
        char *flag = line;
        char *desc = sep + 3;
        while (*flag == ' ' || *flag == '\t') flag++;
        if (flag[0] == '\0' || strchr(flag, ':')) continue;
        list_push(out, flag, desc, 0);
    }
    fclose(fp);
}

static void load_all_use_flags(void) {
    if (cfg.use_flags.len > 0) return;

    const char *base_paths[] = {
        MNT_DIR "/var/db/repos/gentoo/profiles/use.desc",
        "/var/db/repos/gentoo/profiles/use.desc",
        NULL
    };

    for (int i = 0; base_paths[i]; i++) {
        if (file_exists(base_paths[i])) {
            load_use_file(base_paths[i], &cfg.use_flags);
            break;
        }
    }
}

static size_t count_selected_use(void) {
    size_t c = 0;
    for (size_t i = 0; i < cfg.use_flags.len; i++)
        if (cfg.use_flags.data[i].selected) c++;
    return c;
}

static int write_makeconf(void) {
    run_logged("mkdir -p " MNT_DIR "/etc/portage");
    FILE *fp = fopen(MNT_DIR "/etc/portage/make.conf", "w");
    if (!fp) {
        ui_msg("Error", "Failed to write /mnt/gentoo/etc/portage/make.conf");
        return -1;
    }
    fprintf(fp, "COMMON_FLAGS=\"%s\"\n", cfg.cflags);
    fprintf(fp, "CFLAGS=\"${COMMON_FLAGS}\"\n");
    fprintf(fp, "CXXFLAGS=\"${COMMON_FLAGS}\"\n");
    fprintf(fp, "FCFLAGS=\"${COMMON_FLAGS}\"\n");
    fprintf(fp, "FFLAGS=\"${COMMON_FLAGS}\"\n\n");
    fprintf(fp, "MAKEOPTS=\"%s\"\n", cfg.makeopts);
    fprintf(fp, "USE=\"");
    int first = 1;
    if (cfg.use_manual[0]) {
        fprintf(fp, "%s", cfg.use_manual);
        first = 0;
    }
    for (size_t i = 0; i < cfg.use_flags.len; i++) {
        if (cfg.use_flags.data[i].selected) {
            if (!first) fprintf(fp, " ");
            fprintf(fp, "%s", cfg.use_flags.data[i].name);
            first = 0;
        }
    }
    fprintf(fp, "\"\n\n");
    if (cfg.video_cards[0]) fprintf(fp, "VIDEO_CARDS=\"%s\"\n", cfg.video_cards);
    fprintf(fp, "INPUT_DEVICES=\"%s\"\n", cfg.input_devices);
    fprintf(fp, "L10N=\"%s\"\n", cfg.l10n);
    fprintf(fp, "ACCEPT_LICENSE=\"%s\"\n", cfg.accept_license);
    fprintf(fp, "LC_MESSAGES=C.utf8\n");
    return fclose(fp) == 0 ? 0 : -1;
}

static int has_word(const char *list, const char *word) {
    size_t n = strlen(word);
    for (const char *p = list; (p = strstr(p, word)) != NULL; p += n) {
        if ((p == list || p[-1] == ' ') && (p[n] == '\0' || p[n] == ' ')) return 1;
    }
    return 0;
}

static void menu_makeconf(void) {
    while (1) {
        ItemList m;
        list_init(&m);
        char buf[128];
        list_push(&m, "1. CFLAGS / COMMON_FLAGS", cfg.cflags, 0);
        list_push(&m, "2. MAKEOPTS", cfg.makeopts, 0);
        list_push(&m, "3. VIDEO_CARDS", cfg.video_cards[0] ? cfg.video_cards : "(empty)", 0);
        list_push(&m, "4. INPUT_DEVICES", cfg.input_devices, 0);
        list_push(&m, "5. L10N", cfg.l10n, 0);
        list_push(&m, "6. ACCEPT_LICENSE", cfg.accept_license, 0);
        snprintf(buf, sizeof(buf), "selected: %zu of %zu", count_selected_use(), cfg.use_flags.len);
        list_push(&m, "7. Global USE (use.desc)", buf, 0);
        list_push(&m, "8. Manual USE flags input", cfg.use_manual[0] ? cfg.use_manual : "(empty)", 0);
        list_push(&m, "9. Write make.conf", MNT_DIR "/etc/portage/make.conf", 0);

        int idx = ui_menu("Configure make.conf", &m, NULL);
        list_free(&m);
        if (idx < 0) break;

        switch (idx) {
            case 0: ui_input("COMMON_FLAGS", "CFLAGS / COMMON_FLAGS:", cfg.cflags, sizeof(cfg.cflags)); break;
            case 1: ui_input("MAKEOPTS", "MAKEOPTS:", cfg.makeopts, sizeof(cfg.makeopts)); break;
            case 2: {
                ItemList vc;
                list_init(&vc);
                list_push(&vc, "amdgpu", "AMD (modern)", 0);
                list_push(&vc, "radeon", "AMD (legacy)", 0);
                list_push(&vc, "radeonsi", "AMD Gallium3D", 0);
                list_push(&vc, "intel", "Intel legacy", 0);
                list_push(&vc, "iris", "Intel Gallium3D", 0);
                list_push(&vc, "nvidia", "NVIDIA proprietary", 0);
                list_push(&vc, "nouveau", "NVIDIA open", 0);
                list_push(&vc, "vmware", "VMware", 0);
                list_push(&vc, "virtualbox", "VirtualBox", 0);
                list_push(&vc, "qxl", "QEMU QXL", 0);
                list_push(&vc, "virgl", "QEMU VirGL", 0);
                list_push(&vc, "fbdev", "Framebuffer", 0);
                list_push(&vc, "vesa", "VESA fallback", 0);
                for (size_t i = 0; i < vc.len; i++)
                    vc.data[i].selected = has_word(cfg.video_cards, vc.data[i].name);
                ui_checklist("VIDEO_CARDS", &vc);
                cfg.video_cards[0] = '\0';
                for (size_t i = 0; i < vc.len; i++) {
                    if (vc.data[i].selected) {
                        if (cfg.video_cards[0]) strncat(cfg.video_cards, " ", sizeof(cfg.video_cards) - strlen(cfg.video_cards) - 1);
                        strncat(cfg.video_cards, vc.data[i].name, sizeof(cfg.video_cards) - strlen(cfg.video_cards) - 1);
                    }
                }
                list_free(&vc);
                break;
            }
            case 3: ui_input("INPUT_DEVICES", "INPUT_DEVICES:", cfg.input_devices, sizeof(cfg.input_devices)); break;
            case 4: ui_input("L10N", "L10N:", cfg.l10n, sizeof(cfg.l10n)); break;
            case 5: ui_input("ACCEPT_LICENSE", "ACCEPT_LICENSE:", cfg.accept_license, sizeof(cfg.accept_license)); break;
            case 6:
                load_all_use_flags();
                if (cfg.use_flags.len == 0) {
                    ui_msg("USE flags", "use.desc not found. Run emerge-webrsync first or enter manually.");
                } else {
                    ui_checklist("Global USE flags (use.desc)", &cfg.use_flags);
                }
                break;
            case 7: ui_input("USE (manual input)", "Space-separated flags (- prefix allowed):", cfg.use_manual, sizeof(cfg.use_manual)); break;
            case 8:
                if (write_makeconf() == 0)
                    ui_msg("make.conf", "Written to /mnt/gentoo/etc/portage/make.conf");
                break;
        }
    }
}

static void menu_gui(void) {
    ItemList de;
    list_init(&de);
    list_push(&de, "none", "TTY only", 0);
    list_push(&de, "kde-plasma/plasma-meta", "KDE Plasma", 0);
    list_push(&de, "gnome-base/gnome", "GNOME", 0);
    list_push(&de, "xfce-base/xfce4-meta", "Xfce4", 0);
    list_push(&de, "lxqt-base/lxqt-meta", "LXQt", 0);
    list_push(&de, "mate-base/mate", "MATE", 0);
    list_push(&de, "gnome-extra/cinnamon", "Cinnamon", 0);
    list_push(&de, "gnome-extra/budgie-desktop", "Budgie", 0);
    list_push(&de, "x11-wm/enlightenment", "Enlightenment", 0);
    list_push(&de, "x11-wm/i3", "i3wm", 0);
    list_push(&de, "gui-wm/sway", "Sway", 0);
    list_push(&de, "gui-wm/hyprland", "Hyprland", 0);
    list_push(&de, "x11-wm/dwm", "dwm", 0);
    list_push(&de, "x11-wm/awesome", "Awesome", 0);
    list_push(&de, "x11-wm/bspwm", "bspwm", 0);
    list_push(&de, "x11-wm/openbox", "Openbox", 0);
    list_push(&de, "x11-wm/fluxbox", "Fluxbox", 0);
    list_push(&de, "x11-wm/icewm", "IceWM", 0);
    list_push(&de, "x11-wm/jwm", "JWM", 0);
    list_push(&de, "x11-wm/qtile", "Qtile", 0);
    list_push(&de, "x11-wm/xmonad", "xmonad", 0);
    list_push(&de, "x11-wm/herbstluftwm", "herbstluftwm", 0);
    list_push(&de, "gui-wm/river", "River", 0);
    list_push(&de, "gui-wm/labwc", "Labwc", 0);

    int idx = ui_menu("DE / WM", &de, NULL);
    if (idx >= 0) snprintf(cfg.de_wm, sizeof(cfg.de_wm), "%s", de.data[idx].name);
    list_free(&de);

    ItemList dm;
    list_init(&dm);
    list_push(&dm, "none", "No DM (startx)", 0);
    list_push(&dm, "x11-misc/sddm", "SDDM", 0);
    list_push(&dm, "x11-misc/lightdm", "LightDM", 0);
    list_push(&dm, "gnome-base/gdm", "GDM", 0);
    list_push(&dm, "lxde-base/lxdm", "LXDM", 0);
    list_push(&dm, "x11-misc/ly", "Ly (TUI)", 0);
    list_push(&dm, "gui-apps/greetd", "greetd", 0);
    list_push(&dm, "x11-apps/xdm", "XDM", 0);

    idx = ui_menu("Display Manager (DM)", &dm, NULL);
    if (idx >= 0) snprintf(cfg.dm, sizeof(cfg.dm), "%s", dm.data[idx].name);
    list_free(&dm);
}

static void menu_kernel(void) {
    ItemList k;
    list_init(&k);
    list_push(&k, "sources", "gentoo-sources + make menuconfig + build", 0);
    list_push(&k, "bin",     "gentoo-kernel-bin (prebuilt binary)", 0);
    list_push(&k, "dist",    "gentoo-kernel (dist-kernel)", 0);
    list_push(&k, "none",    "Do not touch kernel", 0);
    int idx = ui_menu("Kernel build", &k, NULL);
    if (idx >= 0) snprintf(cfg.kernel_mode, sizeof(cfg.kernel_mode), "%s", k.data[idx].name);
    list_free(&k);

    ItemList b;
    list_init(&b);
    list_push(&b, "grub",         "GRUB2 (UEFI / BIOS)", 0);
    list_push(&b, "systemd-boot", "systemd-boot (UEFI + systemd)", 0);
    list_push(&b, "efibootmgr",   "EFISTUB (manual)", 0);
    list_push(&b, "syslinux",     "Syslinux (BIOS)", 0);
    list_push(&b, "none",         "No bootloader", 0);
    idx = ui_menu("Bootloader", &b, NULL);
    if (idx >= 0) snprintf(cfg.bootloader, sizeof(cfg.bootloader), "%s", b.data[idx].name);
    list_free(&b);
}

static void get_uuid(const char *part, char *out, size_t max_len) {
    out[0] = '\0';
    if (!part[0]) return;
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "blkid -s UUID -o value %s 2>/dev/null", part);
    FILE *fp = popen(cmd, "r");
    if (fp) {
        if (fgets(out, (int)max_len, fp)) trim_nl(out);
        pclose(fp);
    }
}

static void write_stage2(FILE *sf, const char *rfs) {
    fprintf(sf, "#!/usr/bin/env bash\n");
    fprintf(sf, "set -e\n");
    fprintf(sf, "source /etc/profile\n");
    fprintf(sf, "echo '>>> emerge-webrsync'\n");
    fprintf(sf, "emerge-webrsync\n");
    fprintf(sf, "ln -sf '../usr/share/zoneinfo/%s' /etc/localtime\n", cfg.timezone);
        fprintf(sf, "echo '%s' > /etc/hostname\n", cfg.hostname);
    fprintf(sf, "[ -f /etc/conf.d/hostname ] && echo 'hostname=\"%s\"' > /etc/conf.d/hostname\n", cfg.hostname);
    fprintf(sf, "emerge --verbose --update --deep --newuse @world\n");
    fprintf(sf, "emerge app-admin/sudo app-editors/vim sys-apps/pciutils net-misc/dhcpcd\n");

    fprintf(sf, "emerge sys-fs/dosfstools\n");
    if (strcmp(rfs, "xfs") == 0) fprintf(sf, "emerge sys-fs/xfsprogs\n");
    else if (strcmp(rfs, "btrfs") == 0) fprintf(sf, "emerge sys-fs/btrfs-progs\n");
    else if (strcmp(rfs, "f2fs") == 0) fprintf(sf, "emerge sys-fs/f2fs-tools\n");
    else if (strcmp(rfs, "jfs") == 0) fprintf(sf, "emerge sys-fs/jfsutils\n");

    if (strstr(cfg.init, "systemd")) {
        fprintf(sf, "systemctl enable dhcpcd || true\n");
    } else {
        fprintf(sf, "rc-update add dhcpcd default || true\n");
    }

    if (cfg.username[0]) {
        fprintf(sf, "useradd -m -G wheel,audio,video,usb,input -s /bin/bash '%s' || true\n", cfg.username);
        fprintf(sf, "echo 'Password for %s:'\nuntil passwd '%s'; do :; done\n", cfg.username, cfg.username);
        fprintf(sf, "mkdir -p /etc/sudoers.d && echo '%%wheel ALL=(ALL:ALL) ALL' > /etc/sudoers.d/wheel\n");
    }
    fprintf(sf, "echo 'Password for root:'\nuntil passwd; do :; done\n");

    if (strcmp(cfg.kernel_mode, "bin") == 0 || strcmp(cfg.kernel_mode, "dist") == 0) {
        fprintf(sf, "mkdir -p /etc/portage/package.use\n");
        fprintf(sf, "echo 'sys-kernel/installkernel dracut' > /etc/portage/package.use/installkernel\n");
    }

    if (strcmp(cfg.kernel_mode, "sources") == 0) {
        fprintf(sf, "emerge sys-kernel/gentoo-sources sys-kernel/linux-firmware\n");
        fprintf(sf, "eselect kernel set 1\n");
        fprintf(sf, "cd /usr/src/linux && make menuconfig && make %s && make modules_install && make install\n", cfg.makeopts);
    } else if (strcmp(cfg.kernel_mode, "bin") == 0) {
        fprintf(sf, "emerge sys-kernel/gentoo-kernel-bin sys-kernel/linux-firmware\n");
    } else if (strcmp(cfg.kernel_mode, "dist") == 0) {
        fprintf(sf, "emerge sys-kernel/gentoo-kernel sys-kernel/linux-firmware\n");
    }

    if (strcmp(cfg.bootloader, "grub") == 0) {
        fprintf(sf, "emerge sys-boot/grub\n");
        if (cfg.uefi) {
            fprintf(sf, "grub-install --target=x86_64-efi --efi-directory=/boot/efi --bootloader-id=Gentoo\n");
        } else if (cfg.disk[0]) {
            fprintf(sf, "grub-install %s\n", cfg.disk);
        } else {
            fprintf(sf, "echo 'ERROR: disk not set for BIOS grub-install'\n");
        }
        fprintf(sf, "grub-mkconfig -o /boot/grub/grub.cfg\n");
    } else if (strcmp(cfg.bootloader, "systemd-boot") == 0) {
        fprintf(sf, "bootctl install || true\n");
    } else if (strcmp(cfg.bootloader, "efibootmgr") == 0) {
        fprintf(sf, "emerge sys-boot/efibootmgr\n");
        fprintf(sf, "echo 'efibootmgr installed. Configure boot entry manually.'\n");
    } else if (strcmp(cfg.bootloader, "syslinux") == 0) {
        fprintf(sf, "emerge sys-boot/syslinux\n");
        fprintf(sf, "echo 'syslinux installed. Configure /boot/syslinux manually.'\n");
    }

    if (strcmp(cfg.de_wm, "none") != 0) fprintf(sf, "emerge %s || echo '!!! DE/WM FAILED'\n", cfg.de_wm);
    if (strcmp(cfg.dm, "none") != 0) fprintf(sf, "emerge %s || echo '!!! DM FAILED'\n", cfg.dm);

    fprintf(sf, "echo '>>> DONE. Exit chroot (exit) and reboot.'\n");
}

static void run_install(void) {
    if (system("mountpoint -q " MNT_DIR) != 0) {
        ui_msg("Error", "/mnt/gentoo is not mounted. Set up disks and stage3 first.");
        return;
    }
    if (!file_exists(MNT_DIR "/etc/gentoo-release")) {
        ui_msg("Error", "No stage3 in /mnt/gentoo.");
        return;
    }
    if (cfg.uefi && strcmp(cfg.bootloader, "grub") == 0 &&
        system("mountpoint -q " MNT_DIR "/boot/efi") != 0) {
        ui_msg("Error", "UEFI + GRUB needs ESP mounted at /mnt/gentoo/boot/efi.");
        return;
    }

    if (write_makeconf() != 0) return;

    run_logged("cp -L /etc/resolv.conf " MNT_DIR "/etc/");
    run_logged("mountpoint -q " MNT_DIR "/proc || mount --types proc /proc " MNT_DIR "/proc");
    run_logged("mountpoint -q " MNT_DIR "/sys || (mount --rbind /sys " MNT_DIR "/sys && mount --make-rslave " MNT_DIR "/sys)");
    run_logged("mountpoint -q " MNT_DIR "/dev || (mount --rbind /dev " MNT_DIR "/dev && mount --make-rslave " MNT_DIR "/dev)");
    run_logged("mountpoint -q " MNT_DIR "/run || (mount --bind /run " MNT_DIR "/run && mount --make-slave " MNT_DIR "/run)");

    char ruuid[128], buuid[128], suuid[128];
    get_uuid(cfg.root_part, ruuid, sizeof(ruuid));
    get_uuid(cfg.boot_part, buuid, sizeof(buuid));
    get_uuid(cfg.swap_part, suuid, sizeof(suuid));

    char rfs[32], bfs[32];
    detect_fs(cfg.root_part, cfg.root_fs, rfs, sizeof(rfs));
    detect_fs(cfg.boot_part, cfg.boot_fs, bfs, sizeof(bfs));

    FILE *ff = fopen(MNT_DIR "/etc/fstab", "w");
    if (ff) {
        if (ruuid[0]) fprintf(ff, "UUID=%s  /  %s  defaults,noatime  0 1\n", ruuid, rfs);
        if (buuid[0]) fprintf(ff, "UUID=%s  %s  %s  defaults  0 2\n", buuid, cfg.uefi ? "/boot/efi" : "/boot", bfs);
        if (suuid[0]) fprintf(ff, "UUID=%s  none  swap  sw  0 0\n", suuid);
        fclose(ff);
    }

    FILE *sf = fopen(MNT_DIR "/root/rentooldu_stage2.sh", "w");
    if (!sf) {
        ui_msg("Error", "Failed to create /mnt/gentoo/root/rentooldu_stage2.sh");
        return;
    }
    write_stage2(sf, rfs);
    if (fclose(sf) != 0) {
        ui_msg("Error", "Failed to write stage2 script.");
        return;
    }
    run_logged("chmod +x " MNT_DIR "/root/rentooldu_stage2.sh");

    run_external("chroot " MNT_DIR " /root/rentooldu_stage2.sh; rc=$?; "
                 "echo \"stage2 exit code: $rc. Press Enter.\"; read x");
}

int main(void) {
    init_defaults();
    setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    while (1) {
        ItemList main_m;
        list_init(&main_m);
        char b[256];

        snprintf(b, sizeof(b), "%s", cfg.disk[0] ? cfg.disk : "not selected");
        list_push(&main_m, "1. Disks, cfdisk, FS, mount", b, 0);
        list_push(&main_m, "2. Init and Stage3 download", cfg.init, 0);
        list_push(&main_m, "3. Timezone, hostname, user", cfg.timezone, 0);
        snprintf(b, sizeof(b), "USE selected: %zu", count_selected_use());
        list_push(&main_m, "4. make.conf and global USE", b, 0);
        snprintf(b, sizeof(b), "%s | %s", cfg.de_wm, cfg.dm);
        list_push(&main_m, "5. DE / WM and DM", b, 0);
        snprintf(b, sizeof(b), "%s | %s", cfg.kernel_mode, cfg.bootloader);
        list_push(&main_m, "6. Kernel (menuconfig) & boot", b, 0);
        list_push(&main_m, "7. RUN CHROOT + STAGE2", "generates .sh and installs", 0);
        list_push(&main_m, "8. Log (" LOG_FILE ")", "open in less", 0);

        int idx = ui_menu("Main menu", &main_m, NULL);
        list_free(&main_m);
        if (idx < 0) break;

        switch (idx) {
            case 0: menu_disks(); break;
            case 1: menu_stage3(); break;
            case 2: menu_system(); break;
            case 3: menu_makeconf(); break;
            case 4: menu_gui(); break;
            case 5: menu_kernel(); break;
            case 6: run_install(); break;
            case 7: run_external("less " LOG_FILE); break;
        }
    }

    list_free(&cfg.use_flags);
    endwin();
    return 0;
}
