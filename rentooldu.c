/*
 * RentoolDu — Gentoo TUI Installer (C + ncurses + generated stage2 .sh)
 * Build: gcc -O2 -Wall -Wextra rentooldu.c -lncurses -o rentooldu
 */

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

#define MY_DICK_ON "/mnt/gentoo"
#define IF_HERE_ERROR_U_ARE_GAY "/tmp/rentooldu.log"
#define MEIN_KAMPF "https://distfiles.gentoo.org/releases/amd64/autobuilds"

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

static void lsshit(ItemList *l) {
    l->data = NULL;
    l->len = 0;
    l->cap = 0;
}

static void lsfrshit(ItemList *l) {
    for (size_t i = 0; i < l->len; i++) {
        free(l->data[i].name);
        free(l->data[i].desc);
    }
    free(l->data);
    l->data = NULL;
    l->len = 0;
    l->cap = 0;
}

static void lspuss(ItemList *l, const char *name, const char *desc, int sel) {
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

static int uaregay(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static void shitdefults(void) {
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
    cfg.uefi = uaregay("/sys/firmware/efi/efivars") ? 1 : 0;
    lsshit(&cfg.use_flags);
}

static void draw_header(const char *subtitle) {
    int cols = getMXx(stdscr);
    attron(A_REVERSE | A_BOLD);
    mvhline(0, 0, ' ', cols);
    mvprintw(0, 2, "RentoolDu | The Gentoo Installer | UEFI: %s", cfg.uefi ? "YES" : "NO");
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
    mvprintw(LINES - 2, 2, "Нажмите любую клавишу...");
    refresh();
    getch();
}

static int ui_yesno(const char *title, const char *text) {
    clear();
    draw_header(title);
    mvprintw(4, 2, "%s", text);
    mvprintw(LINES - 2, 2, "[y] Да   [n] Нет");
    refresh();
    while (1) {
        int ch = getch();
        if (ch == 'y' || ch == 'Y') return 1;
        if (ch == 'n' || ch == 'N' || ch == 27) return 0;
    }
}

static void ui_input(const char *title, const char *prompt, char *buf, size_t MX_len) {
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
        snprintf(buf, MX_len, "%s", tmp);
    }
}

static int ui_menu(const char *title, const ItemList *list, const char *hint) {
    if (list->len == 0) {
        ui_msg(title, "Список пуст.");
        return -1;
    }
    int cur = 0;
    int top = 0;
    int ch;

    while (1) {
        int MX_rows = LINES - 5;
        if (MX_rows < 3) MX_rows = 3;

        if (cur < top) top = cur;
        if (cur >= top + MX_rows) top = cur - MX_rows + 1;

        clear();
        draw_header(title);

        for (int r = 0; r < MX_rows; r++) {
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
                 hint ? hint : "Up/Down/PgUp/PgDn — навигация | Enter — выбор | q/Esc — назад",
                 cur + 1, list->len);
        refresh();

        ch = getch();
        if (ch == KEY_UP || ch == 'k') {
            if (cur > 0) cur--;
        } else if (ch == KEY_DOWN || ch == 'j') {
            if (cur + 1 < (int)list->len) cur++;
        } else if (ch == KEY_PPAGE) {
            cur -= MX_rows;
            if (cur < 0) cur = 0;
        } else if (ch == KEY_NPAGE) {
            cur += MX_rows;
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
        ui_msg(title, "Список пуст.");
        return;
    }
    int cur = 0;
    int top = 0;
    int ch;

    while (1) {
        int MX_rows = LINES - 5;
        if (MX_rows < 3) MX_rows = 3;

        if (cur < top) top = cur;
        if (cur >= top + MX_rows) top = cur - MX_rows + 1;

        clear();
        draw_header(title);

        for (int r = 0; r < MX_rows; r++) {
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

        mvprintw(LINES - 1, 2, "Space — отметить | Enter/q — готово | PgUp/PgDn — листать | %d/%zu",
                 cur + 1, list->len);
        refresh();

        ch = getch();
        if (ch == KEY_UP || ch == 'k') {
            if (cur > 0) cur--;
        } else if (ch == KEY_DOWN || ch == 'j') {
            if (cur + 1 < (int)list->len) cur++;
        } else if (ch == KEY_PPAGE) {
            cur -= MX_rows;
            if (cur < 0) cur = 0;
        } else if (ch == KEY_NPAGE) {
            cur += MX_rows;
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
    snprintf(buf, sizeof(buf), "%s >> %s 2>&1", cmd, IF_HERE_ERROR_U_ARE_GAY);
    return system(buf);
}

/* ============================================================================
 * 1. Disks, cfdisk, filesystems, mount
 * ============================================================================ */

static void menu_disks(void) {
    ItemList disks;
    lsshit(&disks);

    FILE *fp = popen("lsblk -d -n -o NAME,SIZE,MODEL 2>/dev/null", "r");
    if (fp) {
        char line[512];
        while (fgets(line, sizeof(line), fp)) {
            trim_nl(line);
            char name[64] = {0}, size[64] = {0}, model[256] = {0};
            if (sscanf(line, "%63s %63s %255[^\n]", name, size, model) >= 1) {
                if (strncmp(name, "loop", 4) == 0 || strncmp(name, "sr", 2) == 0 || strncmp(name, "zram", 4) == 0)
                    continue;
                char path[128], desc[320];
                snprintf(path, sizeof(path), "/dev/%s", name);
                snprintf(desc, sizeof(desc), "%s %s", size, model);
                lspuss(&disks, path, desc, 0);
            }
        }
        pclose(fp);
    }

    int idx = ui_menu("Выбор диска для cfdisk", &disks, NULL);
    if (idx < 0) {
        lsfrshit(&disks);
        return;
    }
    snprintf(cfg.disk, sizeof(cfg.disk), "%s", disks.data[idx].name);
    lsfrshit(&disks);

    if (ui_yesno("cfdisk", "Открыть cfdisk на выбранном диске?")) {
        char cmd[256];
        snprintf(cmd, sizeof(cmd), "cfdisk %s", cfg.disk);
        run_external(cmd);
    }

    /* Partitions */
    ItemList parts;
    lsshit(&parts);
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
                lspuss(&parts, path, desc, 0);
            }
        }
        pclose(fp);
    }

    if (parts.len == 0) {
        ui_msg("Разделы", "На диске нет разделов. Необходимо создать их в cfdisk.");
        lsfrshit(&parts);
        return;
    }

    idx = ui_menu("Выбор ROOT (/) раздела", &parts, NULL);
    if (idx >= 0) snprintf(cfg.root_part, sizeof(cfg.root_part), "%s", parts.data[idx].name);
    else { lsfrshit(&parts); return; }

    ItemList fses;
    lsshit(&fses);
    lspuss(&fses, "ext4",     "JournalingFS", 0);
    lspuss(&fses, "xfs",      "FastFS", 0);
    lspuss(&fses, "btrfs",    "SnapshotsFS", 0);
    lspuss(&fses, "f2fs",     "Flash Memory FS", 0);
    lspuss(&fses, "jfs",      "LightFS", 0);
    lspuss(&fses, "reiserfs", "NecroFS", 0);
    lspuss(&fses, "none",     "Не форматировать", 0);

    idx = ui_menu("Файловая система для ROOT", &fses, NULL);
    if (idx >= 0) snprintf(cfg.root_fs, sizeof(cfg.root_fs), "%s", fses.data[idx].name);
    lsfrshit(&fses);

    if (ui_yesno("Boot / ESP", "Указать отдельный /boot или EFI раздел?")) {
        idx = ui_menu("Выбор BOOT / ESP раздела", &parts, NULL);
        if (idx >= 0) {
            snprintf(cfg.boot_part, sizeof(cfg.boot_part), "%s", parts.data[idx].name);
            ItemList bfses;
            lsshit(&bfses);
            lspuss(&bfses, "vfat", "FAT32 (для UEFI обязательно)", 0);
            lspuss(&bfses, "ext4", "EXT4 (BIOS /boot)", 0);
            lspuss(&bfses, "ext2", "EXT2", 0);
            lspuss(&bfses, "none", "Не форматировать", 0);
            int bi = ui_menu("ФС для BOOT", &bfses, NULL);
            if (bi >= 0) snprintf(cfg.boot_fs, sizeof(cfg.boot_fs), "%s", bfses.data[bi].name);
            lsfrshit(&bfses);
        }
    }

    if (ui_yesno("Swap", "Указать swap-раздел?")) {
        idx = ui_menu("Выбор SWAP раздела", &parts, NULL);
        if (idx >= 0) snprintf(cfg.swap_part, sizeof(cfg.swap_part), "%s", parts.data[idx].name);
    }

    lsfrshit(&parts);

    if (ui_yesno("Форматирование и монтирование", "Форматировать выбранные разделы и примонтировать в /mnt/gentoo?")) {
        run_logged("mkdir -p " MY_DICK_ON);
        char mcmd[256] = {0};
        if (strcmp(cfg.root_fs, "ext4") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.ext4 -F %s", cfg.root_part);
        else if (strcmp(cfg.root_fs, "xfs") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.xfs -f %s", cfg.root_part);
        else if (strcmp(cfg.root_fs, "btrfs") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.btrfs -f %s", cfg.root_part);
        else if (strcmp(cfg.root_fs, "f2fs") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.f2fs -f %s", cfg.root_part);
        else if (strcmp(cfg.root_fs, "jfs") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.jfs -q %s", cfg.root_part);
        else if (strcmp(cfg.root_fs, "reiserfs") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.reiserfs -q %s", cfg.root_part);

        if (mcmd[0] && run_logged(mcmd) != 0) {
            ui_msg("Ошибка", "Ошибка mkfs на ROOT. Лог в /tmp/rentooldu.log");
            return;
        }
        snprintf(mcmd, sizeof(mcmd), "mount %s %s", cfg.root_part, MY_DICK_ON);
        if (run_logged(mcmd) != 0) {
            ui_msg("Ошибка", "Не удалось примонтировать ROOT.");
            return;
        }
        if (cfg.boot_part[0]) {
            if (strcmp(cfg.boot_fs, "vfat") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.vfat -F32 %s", cfg.boot_part);
            else if (strcmp(cfg.boot_fs, "ext4") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.ext4 -F %s", cfg.boot_part);
            else if (strcmp(cfg.boot_fs, "ext2") == 0) snprintf(mcmd, sizeof(mcmd), "mkfs.ext2 -F %s", cfg.boot_part);
            else mcmd[0] = '\0';
            if (mcmd[0]) run_logged(mcmd);

            const char *bmp = cfg.uefi ? MY_DICK_ON "/boot/efi" : MY_DICK_ON "/boot";
            snprintf(mcmd, sizeof(mcmd), "mkdir -p %s && mount %s %s", bmp, cfg.boot_part, bmp);
            run_logged(mcmd);
        }
        if (cfg.swap_part[0]) {
            snprintf(mcmd, sizeof(mcmd), "mkswap %s && swapon %s", cfg.swap_part, cfg.swap_part);
            run_logged(mcmd);
        }
        ui_msg("Готово", "Разделы отформатированы и примонтированы в /mnt/gentoo.");
    }
}

/* ============================================================================
 * 2. Init & Stage3
 * ============================================================================ */

static void menu_stage3(void) {
    ItemList inits;
    lsshit(&inits);
    lspuss(&inits, "openrc",          "OpenRC", 0);
    lspuss(&inits, "systemd",         "systemd (ты приёмный, мама не говорила тебе?)", 0);
    lspuss(&inits, "musl",            "musl + OpenRC", 0);
    lspuss(&inits, "hardened-openrc", "Hardened + OpenRC", 0);
    lspuss(&inits, "desktop-openrc",  "Desktop profile (OpenRC)", 0);
    lspuss(&inits, "desktop-systemd", "Desktop profile (systemd)", 0);

    int idx = ui_menu("Выбор Init / профиля Stage3", &inits, NULL);
    if (idx < 0) {
        lsfrshit(&inits);
        return;
    }
    snprintf(cfg.init, sizeof(cfg.init), "%s", inits.data[idx].name);
    lsfrshit(&inits);

    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "curl -fsSL %s/latest-stage3-amd64-%s.txt 2>/dev/null | grep -E '^[0-9]{8}T' | awk '{print $1}' | head -n 1",
             MEIN_KAMPF, cfg.init);
    FILE *fp = popen(cmd, "r");
    char path[256] = {0};
    if (fp) {
        if (fgets(path, sizeof(path), fp)) trim_nl(path);
        pclose(fp);
    }

    if (path[0]) {
        snprintf(cfg.stage_url, sizeof(cfg.stage_url), "%s/%s", MEIN_KAMPF, path);
    } else {
        ui_input("URL Stage3 вручную", "Не удалось получить latest-*.txt. Введите прямой URL:", cfg.stage_url, sizeof(cfg.stage_url));
    }

    if (cfg.stage_url[0] && ui_yesno("Stage3", cfg.stage_url)) {
        char dl_cmd[1024];
        snprintf(dl_cmd, sizeof(dl_cmd),
                 "mkdir -p %s && cd %s && curl -fL -O '%s' && tar xpvf stage3-*.tar.* --xattrs-include='*.*' --numeric-owner && rm -f stage3-*.tar.*",
                 MY_DICK_ON, MY_DICK_ON, cfg.stage_url);
        if (run_external(dl_cmd) == 0) {
            ui_msg("Stage3", "Распаковка завершена.");
        } else {
            ui_msg("Stage3", "Ошибка скачивания или распаковки.");
        }
    }
}

/* ============================================================================
 * 3. Timezone, Hostname, User
 * ============================================================================ */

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

        char full[512], nrel[256];
        snprintf(full, sizeof(full), "%s/%s", path, de->d_name);
        if (rel[0]) snprintf(nrel, sizeof(nrel), "%s/%s", rel, de->d_name);
        else snprintf(nrel, sizeof(nrel), "%s", de->d_name);

        struct stat st;
        if (stat(full, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                scan_zoneinfo(base, nrel, out);
            } else if (S_ISREG(st.st_mode)) {
                lspuss(out, nrel, "", 0);
            }
        }
    }
    closedir(d);
}

static int item_cmp(const void *a, const void *b) {
    return strcmp(((const Item *)a)->name, ((const Item *)b)->name);
}

static void menu_system(void) {
    ItemList zones;
    lsshit(&zones);
    scan_zoneinfo("/usr/share/zoneinfo", "", &zones);
    if (zones.len > 0) {
        qsort(zones.data, zones.len, sizeof(Item), item_cmp);
        int idx = ui_menu("Часовой пояс", &zones, NULL);
        if (idx >= 0) snprintf(cfg.timezone, sizeof(cfg.timezone), "%s", zones.data[idx].name);
    }
    lsfrshit(&zones);

    ui_input("Hostname", "Имя хоста:", cfg.hostname, sizeof(cfg.hostname));
    ui_input("Пользователь", "Имя обычного юзера (пусто — только root):", cfg.username, sizeof(cfg.username));
}

/* ============================================================================
 * 4. make.conf + ALL USE flags from use.desc & use.local.desc
 * ============================================================================ */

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
        if (flag[0] == '\0') continue;
        lspuss(out, flag, desc, 0);
    }
    fclose(fp);
}

static void load_all_use_flags(void) {
    if (cfg.use_flags.len > 0) return;

    const char *base_paths[] = {
        MY_DICK_ON "/var/db/repos/gentoo/profiles/use.desc",
        "/var/db/repos/gentoo/profiles/use.desc",
        NULL
    };
    const char *local_paths[] = {
        MY_DICK_ON "/var/db/repos/gentoo/profiles/use.local.desc",
        "/var/db/repos/gentoo/profiles/use.local.desc",
        NULL
    };

    for (int i = 0; base_paths[i]; i++) {
        if (uaregay(base_paths[i])) {
            load_use_file(base_paths[i], &cfg.use_flags);
            break;
        }
    }
    for (int i = 0; local_paths[i]; i++) {
        if (uaregay(local_paths[i])) {
            load_use_file(local_paths[i], &cfg.use_flags);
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

static void write_makeconf(void) {
    run_logged("mkdir -p " MY_DICK_ON "/etc/portage");
    FILE *fp = fopen(MY_DICK_ON "/etc/portage/make.conf", "w");
    if (!fp) {
        ui_msg("Ошибка", "Не удалось записать /mnt/gentoo/etc/portage/make.conf");
        return;
    }
    fprintf(fp, "# Сгенерировано RentoolDu\n");
    fprintf(fp, "COMMON_FLAGS=\"%s\"\n", cfg.cflags);
    fprintf(fp, "CFLAGS=\"${COMMON_FLAGS}\"\n");
    fprintf(fp, "CXXFLAGS=\"${COMMON_FLAGS}\"\n");
    fprintf(fp, "FCFLAGS=\"${COMMON_FLAGS}\"\n");
    fprintf(fp, "FFLAGS=\"${COMMON_FLAGS}\"\n\n");
    fprintf(fp, "MAKEOPTS=\"%s\"\n", cfg.makeopts);
    fprintf(fp, "USE=\"%s", cfg.use_manual);
    for (size_t i = 0; i < cfg.use_flags.len; i++) {
        if (cfg.use_flags.data[i].selected) {
            fprintf(fp, " %s", cfg.use_flags.data[i].name);
        }
    }
    fprintf(fp, "\"\n\n");
    fprintf(fp, "VIDEO_CARDS=\"%s\"\n", cfg.video_cards);
    fprintf(fp, "INPUT_DEVICES=\"%s\"\n", cfg.input_devices);
    fprintf(fp, "L10N=\"%s\"\n", cfg.l10n);
    fprintf(fp, "ACCEPT_LICENSE=\"%s\"\n", cfg.accept_license);
    fprintf(fp, "LC_MESSAGES=C.utf8\n");
    fclose(fp);
}

static void menu_makeconf(void) {
    while (1) {
        ItemList m;
        lsshit(&m);
        char buf[128];
        lspuss(&m, "1. CFLAGS / COMMON_FLAGS", cfg.cflags, 0);
        lspuss(&m, "2. MAKEOPTS", cfg.makeopts, 0);
        lspuss(&m, "3. VIDEO_CARDS", cfg.video_cards[0] ? cfg.video_cards : "(пусто)", 0);
        lspuss(&m, "4. INPUT_DEVICES", cfg.input_devices, 0);
        lspuss(&m, "5. L10N", cfg.l10n, 0);
        lspuss(&m, "6. ACCEPT_LICENSE", cfg.accept_license, 0);
        snprintf(buf, sizeof(buf), "отмечено: %zu из %zu", count_selected_use(), cfg.use_flags.len);
        lspuss(&m, "7. ВСЕ USE (use.desc + local)", buf, 0);
        lspuss(&m, "8. Ручной ввод USE-флагов", cfg.use_manual[0] ? cfg.use_manual : "(пусто)", 0);
        lspuss(&m, "9. Записать make.conf", MY_DICK_ON "/etc/portage/make.conf", 0);

        int idx = ui_menu("Настройка make.conf", &m, NULL);
        lsfrshit(&m);
        if (idx < 0) break;

        switch (idx) {
            case 0: ui_input("COMMON_FLAGS", "CFLAGS / COMMON_FLAGS:", cfg.cflags, sizeof(cfg.cflags)); break;
            case 1: ui_input("MAKEOPTS", "MAKEOPTS:", cfg.makeopts, sizeof(cfg.makeopts)); break;
            case 2: {
                ItemList vc;
                lsshit(&vc);
                lspuss(&vc, "amdgpu", "AMD (новые)", 0);
                lspuss(&vc, "radeon", "AMD (старые)", 0);
                lspuss(&vc, "radeonsi", "AMD Gallium3D", 0);
                lspuss(&vc, "intel", "Intel legacy", 0);
                lspuss(&vc, "iris", "Intel Gallium3D", 0);
                lspuss(&vc, "nvidia", "NVIDIA proprietary", 0);
                lspuss(&vc, "nouveau", "NVIDIA open", 0);
                lspuss(&vc, "vmware", "VMware", 0);
                lspuss(&vc, "virtualbox", "VirtualBox", 0);
                lspuss(&vc, "qxl", "QEMU QXL", 0);
                lspuss(&vc, "virgl", "QEMU VirGL", 0);
                lspuss(&vc, "fbdev", "Framebuffer", 0);
                lspuss(&vc, "vesa", "VESA fallback", 0);
                ui_checklist("VIDEO_CARDS", &vc);
                cfg.video_cards[0] = '\0';
                for (size_t i = 0; i < vc.len; i++) {
                    if (vc.data[i].selected) {
                        if (cfg.video_cards[0]) strncat(cfg.video_cards, " ", sizeof(cfg.video_cards) - strlen(cfg.video_cards) - 1);
                        strncat(cfg.video_cards, vc.data[i].name, sizeof(cfg.video_cards) - strlen(cfg.video_cards) - 1);
                    }
                }
                lsfrshit(&vc);
                break;
            }
            case 3: ui_input("INPUT_DEVICES", "INPUT_DEVICES:", cfg.input_devices, sizeof(cfg.input_devices)); break;
            case 4: ui_input("L10N", "L10N:", cfg.l10n, sizeof(cfg.l10n)); break;
            case 5: ui_input("ACCEPT_LICENSE", "ACCEPT_LICENSE:", cfg.accept_license, sizeof(cfg.accept_license)); break;
            case 6:
                load_all_use_flags();
                if (cfg.use_flags.len == 0) {
                    ui_msg("USE-флаги", "use.desc не найден. Сначала сделайте emerge-webrsync или укажи вручную.");
                } else {
                    ui_checklist("ВСЕ USE-флаги (use.desc + use.local.desc)", &cfg.use_flags);
                }
                break;
            case 7: ui_input("USE (ручной ввод)", "Флаги через пробел (можно с -):", cfg.use_manual, sizeof(cfg.use_manual)); break;
            case 8:
                write_makeconf();
                ui_msg("make.conf", "Записано в /mnt/gentoo/etc/portage/make.conf");
                break;
        }
    }
}

/* ============================================================================
 * 5. DE / WM & DM
 * ============================================================================ */

static void menu_gui(void) {
    ItemList de;
    lsshit(&de);
    lspuss(&de, "none", "Только TTY", 0);
    lspuss(&de, "kde-plasma/plasma-meta", "KDE Plasma", 0);
    lspuss(&de, "gnome-base/gnome", "GNOME", 0);
    lspuss(&de, "xfce-base/xfce4-meta", "Xfce4", 0);
    lspuss(&de, "lxqt-base/lxqt-meta", "LXQt", 0);
    lspuss(&de, "mate-base/mate", "MATE", 0);
    lspuss(&de, "gnome-extra/cinnamon", "Cinnamon", 0);
    lspuss(&de, "gnome-extra/budgie-desktop", "Budgie", 0);
    lspuss(&de, "x11-wm/enlightenment", "Enlightenment", 0);
    lspuss(&de, "x11-wm/i3", "i3wm", 0);
    lspuss(&de, "gui-wm/sway", "Sway", 0);
    lspuss(&de, "gui-wm/hyprland", "Hyprland", 0);
    lspuss(&de, "x11-wm/dwm", "dwm", 0);
    lspuss(&de, "x11-wm/awesome", "Awesome", 0);
    lspuss(&de, "x11-wm/bspwm", "bspwm", 0);
    lspuss(&de, "x11-wm/openbox", "Openbox", 0);
    lspuss(&de, "x11-wm/fluxbox", "Fluxbox", 0);
    lspuss(&de, "x11-wm/icewm", "IceWM", 0);
    lspuss(&de, "x11-wm/jwm", "JWM", 0);
    lspuss(&de, "x11-wm/qtile", "Qtile", 0);
    lspuss(&de, "x11-wm/xmonad", "xmonad", 0);
    lspuss(&de, "x11-wm/herbstluftwm", "herbstluftwm", 0);
    lspuss(&de, "gui-wm/river", "River", 0);
    lspuss(&de, "gui-wm/labwc", "Labwc", 0);

    int idx = ui_menu("DE / WM", &de, NULL);
    if (idx >= 0) snprintf(cfg.de_wm, sizeof(cfg.de_wm), "%s", de.data[idx].name);
    lsfrshit(&de);

    ItemList dm;
    lsshit(&dm);
    lspuss(&dm, "none", "Без DM (startx)", 0);
    lspuss(&dm, "x11-misc/sddm", "SDDM", 0);
    lspuss(&dm, "x11-misc/lightdm", "LightDM", 0);
    lspuss(&dm, "gnome-base/gdm", "GDM", 0);
    lspuss(&dm, "lxde-base/lxdm", "LXDM", 0);
    lspuss(&dm, "x11-misc/ly", "Ly (TUI)", 0);
    lspuss(&dm, "gui-apps/greetd", "greetd", 0);
    lspuss(&dm, "x11-apps/xdm", "XDM", 0);

    idx = ui_menu("Display Manager (DM)", &dm, NULL);
    if (idx >= 0) snprintf(cfg.dm, sizeof(cfg.dm), "%s", dm.data[idx].name);
    lsfrshit(&dm);
}

/* ============================================================================
 * 6. Kernel & Bootloader
 * ============================================================================ */

static void menu_kernel(void) {
    ItemList k;
    lsshit(&k);
    lspuss(&k, "sources", "gentoo-sources + make menuconfig + сборка", 0);
    lspuss(&k, "bin",     "gentoo-kernel-bin (готовое бинарное)", 0);
    lspuss(&k, "dist",    "gentoo-kernel (dist-kernel)", 0);
    lspuss(&k, "none",    "Не трогать ядро", 0);
    int idx = ui_menu("Сборка ядра", &k, NULL);
    if (idx >= 0) snprintf(cfg.kernel_mode, sizeof(cfg.kernel_mode), "%s", k.data[idx].name);
    lsfrshit(&k);

    ItemList b;
    lsshit(&b);
    lspuss(&b, "grub",         "GRUB2 (UEFI / BIOS)", 0);
    lspuss(&b, "systemd-boot", "systemd-boot (UEFI + systemd)", 0);
    lspuss(&b, "efibootmgr",   "EFISTUB (вручную)", 0);
    lspuss(&b, "syslinux",     "Syslinux (BIOS)", 0);
    lspuss(&b, "none",         "Без загрузчика", 0);
    idx = ui_menu("Загрузчик", &b, NULL);
    if (idx >= 0) snprintf(cfg.bootloader, sizeof(cfg.bootloader), "%s", b.data[idx].name);
    lsfrshit(&b);
}

/* ============================================================================
 * 7. Generate stage2.sh + fstab + run chroot
 * ============================================================================ */

static void get_uuid(const char *part, char *out, size_t MX_len) {
    out[0] = '\0';
    if (!part[0]) return;
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "blkid -s UUID -o value %s 2>/dev/null", part);
    FILE *fp = popen(cmd, "r");
    if (fp) {
        if (fgets(out, (int)MX_len, fp)) trim_nl(out);
        pclose(fp);
    }
}

static void run_install(void) {
    if (system("mountpoint -q " MY_DICK_ON) != 0) {
        ui_msg("Ошибка", "/mnt/gentoo не примонтирован. Сначала диски и stage3.");
        return;
    }

    write_makeconf();

    run_logged("cp -L /etc/resolv.conf " MY_DICK_ON "/etc/");
    run_logged("mount --types proc /proc " MY_DICK_ON "/proc");
    run_logged("mount --rbind /sys " MY_DICK_ON "/sys && mount --make-rslave " MY_DICK_ON "/sys");
    run_logged("mount --rbind /dev " MY_DICK_ON "/dev && mount --make-rslave " MY_DICK_ON "/dev");
    run_logged("mount --bind /run " MY_DICK_ON "/run && mount --make-slave " MY_DICK_ON "/run");

    /* fstab */
    char ruuid[128], buuid[128], suuid[128];
    get_uuid(cfg.root_part, ruuid, sizeof(ruuid));
    get_uuid(cfg.boot_part, buuid, sizeof(buuid));
    get_uuid(cfg.swap_part, suuid, sizeof(suuid));

    FILE *ff = fopen(MY_DICK_ON "/etc/fstab", "w");
    if (ff) {
        fprintf(ff, "# Сгенерировано RentoolDu\n");
        if (ruuid[0]) fprintf(ff, "UUID=%s  /  %s  defaults,noatime  0 1\n", ruuid, cfg.root_fs);
        if (buuid[0]) fprintf(ff, "UUID=%s  %s  %s  defaults  0 2\n", buuid, cfg.uefi ? "/boot/efi" : "/boot", cfg.boot_fs);
        if (suuid[0]) fprintf(ff, "UUID=%s  none  swap  sw  0 0\n", suuid);
        fclose(ff);
    }

    /* stage2 .sh */
    FILE *sf = fopen(MY_DICK_ON "/root/rentooldu_stage2.sh", "w");
    if (!sf) {
        ui_msg("Ошибка", "Не удалось создать /mnt/gentoo/root/rentooldu_stage2.sh");
        return;
    }
    fprintf(sf, "#!/usr/bin/env bash\n");
    fprintf(sf, "set -e\n");
    fprintf(sf, "source /etc/profile\n");
    fprintf(sf, "echo '>>> emerge-webrsync'\n");
    fprintf(sf, "emerge-webrsync\n");
    fprintf(sf, "echo '%s' > /etc/timezone\n", cfg.timezone);
    fprintf(sf, "emerge --config sys-libs/timezone-data\n");
    fprintf(sf, "echo '%s' > /etc/hostname\n", cfg.hostname);
    fprintf(sf, "[ -f /etc/conf.d/hostname ] && echo 'hostname=\"%s\"' > /etc/conf.d/hostname\n", cfg.hostname);
    fprintf(sf, "emerge --verbose --update --deep --newuse @world\n");
    fprintf(sf, "emerge app-admin/sudo app-editors/vim sys-apps/pciutils net-misc/dhcpcd\n");

    if (cfg.username[0]) {
        fprintf(sf, "useradd -m -G wheel,audio,video,usb,input -s /bin/bash '%s' || true\n", cfg.username);
        fprintf(sf, "echo 'Пароль для %s:'\npasswd '%s'\n", cfg.username, cfg.username);
    }
    fprintf(sf, "echo 'Пароль для root:'\npasswd\n");

    if (strcmp(cfg.kernel_mode, "sources") == 0) {
        fprintf(sf, "emerge sys-kernel/gentoo-sources sys-kernel/linux-firmware\n");
        fprintf(sf, "cd /usr/src/linux && make menuconfig && make %s && make modules_install && make install\n", cfg.makeopts);
    } else if (strcmp(cfg.kernel_mode, "bin") == 0) {
        fprintf(sf, "emerge sys-kernel/gentoo-kernel-bin sys-kernel/linux-firmware\n");
    } else if (strcmp(cfg.kernel_mode, "dist") == 0) {
        fprintf(sf, "emerge sys-kernel/gentoo-kernel sys-kernel/linux-firmware\n");
    }

    if (strcmp(cfg.de_wm, "none") != 0) fprintf(sf, "emerge %s\n", cfg.de_wm);
    if (strcmp(cfg.dm, "none") != 0) fprintf(sf, "emerge %s\n", cfg.dm);

    if (strcmp(cfg.bootloader, "grub") == 0) {
        fprintf(sf, "emerge sys-boot/grub\n");
        if (cfg.uefi) fprintf(sf, "grub-install --target=x86_64-efi --efi-directory=/boot/efi --bootloader-id=Gentoo\n");
        else fprintf(sf, "grub-install %s\n", cfg.disk);
        fprintf(sf, "grub-mkconfig -o /boot/grub/grub.cfg\n");
    } else if (strcmp(cfg.bootloader, "systemd-boot") == 0) {
        fprintf(sf, "bootctl install || true\n");
    }

    fprintf(sf, "echo '>>> ГОТОВО. Выйдите из chroot (exit) и перезагрузитесь.'\n");
    fclose(sf);
    run_logged("chmod +x " MY_DICK_ON "/root/rentooldu_stage2.sh");

    run_external("chroot " MY_DICK_ON " /root/rentooldu_stage2.sh");
}

int main(void) {
    shitdefults();
    setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);

    while (1) {
        ItemList main_m;
        lsshit(&main_m);
        char b[256];

        snprintf(b, sizeof(b), "%s", cfg.disk[0] ? cfg.disk : "не выбран");
        lspuss(&main_m, "1. Диски, cfdisk, ФС, mount", b, 0);
        lspuss(&main_m, "2. Init и загрузка Stage3", cfg.init, 0);
        lspuss(&main_m, "3. Таймзона, hostname, юзер", cfg.timezone, 0);
        snprintf(b, sizeof(b), "USE выбрано: %zu", count_selected_use());
        lspuss(&main_m, "4. make.conf и ВСЕ USE-флаги", b, 0);
        snprintf(b, sizeof(b), "%s | %s", cfg.de_wm, cfg.dm);
        lspuss(&main_m, "5. DE / WM и DM", b, 0);
        snprintf(b, sizeof(b), "%s | %s", cfg.kernel_mode, cfg.bootloader);
        lspuss(&main_m, "6. Ядро (menuconfig) и boot", b, 0);
        lspuss(&main_m, "7. ЗАПУСТИТЬ CHROOT + STAGE2", "генерирует .sh и ставит", 0);
        lspuss(&main_m, "8. Лог (" IF_HERE_ERROR_U_ARE_GAY ")", "открыть less", 0);

        int idx = ui_menu("Главное меню", &main_m, NULL);
        lsfrshit(&main_m);
        if (idx < 0) break;

        switch (idx) {
            case 0: menu_disks(); break;
            case 1: menu_stage3(); break;
            case 2: menu_system(); break;
            case 3: menu_makeconf(); break;
            case 4: menu_gui(); break;
            case 5: menu_kernel(); break;
            case 6: run_install(); break;
            case 7: run_external("less " IF_HERE_ERROR_U_ARE_GAY); break;
        }
    }

    lsfrshit(&cfg.use_flags);
    endwin();
    return 0;
}