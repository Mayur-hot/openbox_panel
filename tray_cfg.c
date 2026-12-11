#include "panel.h"

static char *tray_ini_path(void) {
    return g_build_filename(g_get_user_config_dir(), "my-panel", "panel.ini", NULL);
}

GHashTable *tray_load_hidden_keys(void) {
    GHashTable *set = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    char *path = tray_ini_path();
    GKeyFile *kf = g_key_file_new();

    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        gsize len = 0;
        char **list = g_key_file_get_string_list(kf, "tray", "hidden", &len, NULL);
        if (list) {
            for (gsize i = 0; i < len; i++) {
                if (list[i] && *list[i]) {
                    g_hash_table_add(set, g_strdup(list[i]));
                }
            }
            g_strfreev(list);
        }
    }
    g_key_file_free(kf);
    g_free(path);
    return set;
}

void tray_save_hidden_keys(GHashTable *set) {
    char *path = tray_ini_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);

    GPtrArray *arr = g_ptr_array_new();
    GHashTableIter iter;
    gpointer k;
    g_hash_table_iter_init(&iter, set);
    while (g_hash_table_iter_next(&iter, &k, NULL)) {
        g_ptr_array_add(arr, k);
    }

    if (arr->len > 0) {
        g_key_file_set_string_list(kf, "tray", "hidden",
                                   (const char *const *)arr->pdata, arr->len);
    } else {
        g_key_file_remove_key(kf, "tray", "hidden", NULL);
    }
    g_ptr_array_free(arr, TRUE);

    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}
