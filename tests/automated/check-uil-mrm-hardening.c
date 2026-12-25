/*
 * Runtime regression proof for:
 *  1. UIL OBJECTS = module default class IDs > 127 under -fsigned-char
 *     (UilSymDef.h b_object_info / b_variant_info unsigned char).
 *  2. Zero-initialized Mrm IDB record buffers (no heap canary leaked into
 *     generated .uid files across fresh allocations and buffer-pool reuse).
 */
#include <uil/UilDef.h>

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char kCanary[] = "CKMOTIF_HEAP_CANARY_241_UNINIT!!";

static int
write_text_file(const char *path, const char *content)
{
    FILE *fp = fopen(path, "wb");
    if (fp == NULL)
        return 0;
    if (fwrite(content, 1, strlen(content), fp) != strlen(content)) {
        fclose(fp);
        return 0;
    }
    return fclose(fp) == 0;
}

static unsigned char *
read_binary_file(const char *path, size_t *size_out)
{
    FILE *fp = fopen(path, "rb");
    long length;
    unsigned char *buf;
    if (fp == NULL)
        return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }
    length = ftell(fp);
    if (length <= 0 || fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return NULL;
    }
    buf = (unsigned char *)malloc((size_t)length);
    if (buf == NULL) {
        fclose(fp);
        return NULL;
    }
    if (fread(buf, 1, (size_t)length, fp) != (size_t)length) {
        free(buf);
        fclose(fp);
        return NULL;
    }
    fclose(fp);
    *size_out = (size_t)length;
    return buf;
}

static void
poison_heap_4k_blocks(void)
{
    enum { kBlocks = 32, kSize = 4096 };
    void *ptrs[kBlocks];
    size_t canary_len = strlen(kCanary);
    int i;

    for (i = 0; i < kBlocks; ++i) {
        size_t off = 0;
        char *p = (char *)malloc(kSize);
        ptrs[i] = p;
        if (p == NULL)
            continue;
        while (off + canary_len <= kSize) {
            memcpy(p + off, kCanary, canary_len);
            off += canary_len;
        }
    }
    for (i = kBlocks - 1; i >= 0; --i) {
        free(ptrs[i]);
    }
}

static int
contains_bytes(const unsigned char *haystack, size_t hay_len,
               const char *needle, size_t needle_len)
{
    size_t i;
    if (needle_len == 0 || needle_len > hay_len)
        return 0;
    for (i = 0; i + needle_len <= hay_len; ++i) {
        if (memcmp(haystack + i, needle, needle_len) == 0)
            return 1;
    }
    return 0;
}

int
main(int argc, char **argv)
{
    const char *out_dir;
    char uil_path[512];
    char uid_path[512];
    char *uil_buf;
    size_t uil_cap = 65536;
    size_t uil_len = 0;
    int i;
    Uil_command_type cmd;
    Uil_compile_desc_type desc;
    Uil_status_type status;
    sym_root_entry_type *root;
    sym_def_obj_entry_type *def_obj;
    int saw_high_id = 0;
    int def_obj_count = 0;
    unsigned char *uid_bytes;
    size_t uid_size = 0;

    if (argc < 2) {
        fprintf(stderr, "usage: %s OUTPUT_DIR\n", argv[0]);
        return 2;
    }
    out_dir = argv[1];
    snprintf(uil_path, sizeof(uil_path), "%s/objects_and_pool.uil", out_dir);
    snprintf(uid_path, sizeof(uid_path), "%s/objects_and_pool.uid", out_dir);

    /* Ensure the binary was built with signed char semantics if requested,
     * and verify sym_def_obj_entry_type fields are strictly unsigned. */
    {
        sym_def_obj_entry_type probe;
        memset(&probe, 0, sizeof(probe));
        probe.b_object_info = (unsigned char)135;
        probe.b_variant_info = (unsigned char)200;
        if ((int)probe.b_object_info != 135 || (int)probe.b_variant_info != 200) {
            fprintf(stderr,
                    "FAIL: sym_def_obj_entry_type fields sign-extended: obj=%d var=%d\n",
                    (int)probe.b_object_info, (int)probe.b_variant_info);
            return 1;
        }
    }

    /* Build a UIL module that names ABI 9 additive classes (>127) in OBJECTS =
     * and defines enough string values (>12 records) to force Mrm buffer pool
     * eviction and Idb__BM_InitRecord reuse. */
    uil_buf = (char *)malloc(uil_cap);
    if (uil_buf == NULL)
        return 1;
    uil_len += (size_t)snprintf(
        uil_buf + uil_len, uil_cap - uil_len,
        "module objects_and_pool\n"
        "  objects = {\n"
        "    XmTreeView = widget;\n"
        "    XmToast = widget;\n"
        "    XmToggleSwitch = widget;\n"
        "    XmToolbar = widget;\n"
        "    XmTimePicker = widget;\n"
        "    XmTeachingTip = widget;\n"
        "    XmHeaderBar = widget;\n"
        "    XmLabeledScale = widget;\n"
        "    XmGridLayout = widget;\n"
        "    XmDockLayout = widget;\n"
        "    XmSplitLayout = widget;\n"
        "    XmStackLayout = widget;\n"
        "    XmOverlayLayout = widget;\n"
        "    XmFlexLayout = widget;\n"
        "  }\n"
        "value\n");
    for (i = 0; i < 160; ++i) {
        uil_len += (size_t)snprintf(
            uil_buf + uil_len, uil_cap - uil_len,
            "  val_%03d : exported 'payload_%03d_abcdefghijklmnopqrstuvwxyz0123456789_ABCDEFGHIJKLMNOPQRSTUVWXYZ';\n",
            i, i);
    }
    uil_len += (size_t)snprintf(
        uil_buf + uil_len, uil_cap - uil_len,
        "object root_box : XmStackLayout {\n"
        "  controls {\n"
        "    XmHeaderBar hdr;\n"
        "    XmTreeView tree;\n"
        "  };\n"
        "};\n"
        "object hdr : XmHeaderBar {};\n"
        "object tree : XmTreeView {};\n"
        "end module;\n");

    if (!write_text_file(uil_path, uil_buf)) {
        fprintf(stderr, "FAIL: could not write %s\n", uil_path);
        free(uil_buf);
        return 1;
    }
    free(uil_buf);

    /* Poison freed 4 KiB heap blocks immediately before Uil() allocates IDB buffers. */
    poison_heap_4k_blocks();

    memset(&cmd, 0, sizeof(cmd));
    memset(&desc, 0, sizeof(desc));
    cmd.source_file = uil_path;
    cmd.resource_file = uid_path;
    cmd.resource_file_flag = 1;
    cmd.parse_tree_flag = 1;
    cmd.report_warn_msg_flag = 1;

    status = Uil(&cmd, &desc, NULL, NULL, NULL, NULL);
    if (status != Uil_k_success_status && status != Uil_k_info_status) {
        fprintf(stderr, "FAIL: Uil() returned status %u (errors=%u severe=%u)\n",
                status,
                desc.message_count[Uil_k_error_status],
                desc.message_count[Uil_k_severe_status]);
        return 1;
    }

    root = (sym_root_entry_type *)desc.parse_tree_root;
    if (root == NULL || root->module_hdr == NULL || root->module_hdr->az_def_obj == NULL) {
        fprintf(stderr, "FAIL: missing module default objects parse tree\n");
        return 1;
    }

    if (uil_max_object <= 127) {
        fprintf(stderr, "FAIL: expected uil_max_object > 127, got %d\n", uil_max_object);
        return 1;
    }

    /* Walk module OBJECTS = entries (the first node holds the OBJECTS= header). */
    for (def_obj = root->module_hdr->az_def_obj; def_obj != NULL; def_obj = def_obj->next) {
        int obj_id = (int)def_obj->b_object_info;
        int var_id = (int)def_obj->b_variant_info;
        if (obj_id == 0 && var_id == 0)
            continue;
        def_obj_count++;
        if (obj_id <= 0 || obj_id > uil_max_object) {
            fprintf(stderr,
                    "FAIL: module OBJECTS = entry out of bounds: obj_id=%d (uil_max_object=%d)\n",
                    obj_id, uil_max_object);
            return 1;
        }
        if (var_id <= 0) {
            fprintf(stderr, "FAIL: module OBJECTS = variant non-positive: var_id=%d\n", var_id);
            return 1;
        }
        if (obj_id > 127)
            saw_high_id++;
    }

    if (def_obj_count < 14 || saw_high_id == 0) {
        fprintf(stderr,
                "FAIL: expected >=14 OBJECTS= entries with at least one ID > 127 (got count=%d high=%d)\n",
                def_obj_count, saw_high_id);
        return 1;
    }

    uid_bytes = read_binary_file(uid_path, &uid_size);
    if (uid_bytes == NULL || uid_size < 4096U * 3U) {
        fprintf(stderr, "FAIL: generated .uid missing or unexpectedly small (%zu bytes)\n",
                uid_size);
        free(uid_bytes);
        return 1;
    }
    if (contains_bytes(uid_bytes, uid_size, kCanary, strlen(kCanary))) {
        fprintf(stderr, "FAIL: uninitialized heap canary leaked into %s (%zu bytes)\n",
                uid_path, uid_size);
        free(uid_bytes);
        return 1;
    }
    free(uid_bytes);

    printf("PASS uil-mrm-hardening: objects=%d high_ids=%d uil_max_object=%d uid_bytes=%zu (no canary leak)\n",
           def_obj_count, saw_high_id, uil_max_object, uid_size);
    return 0;
}
