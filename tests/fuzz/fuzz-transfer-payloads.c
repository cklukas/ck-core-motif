/*
 * Fuzz target: WP-50 XDND/clipboard URI-list and PNG payload validators
 * (XmeParseUriList, XmeFreeUriList, XmeFormatUriList, XmeUriToLocalPath,
 * XmeValidatePngData from lib/Xm/Transfer.c).
 *
 * run-fuzz.py cuts the exact production definitions out of lib/Xm/Transfer.c
 * into production.h.  The harness exercises URI-list parsing, local file://
 * path decoding, format/re-parse round-trips, and PNG signature/IHDR/chunk
 * validation on every input inside exact-sized heap copies so over-reads are
 * caught by AddressSanitizer.
 */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <X11/Intrinsic.h>
#include <Xm/Transfer.h>

#include FUZZ_PRODUCTION_H

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    /* Exact-sized heap buffer (no trailing NUL) to catch any out-of-bounds read. */
    char *raw = (char *)malloc(size ? size : 1U);
    if (!raw)
        abort();
    if (size)
        memcpy(raw, data, size);

    /* 1. URI-list parser + per-URI local-path decode + format/re-parse round-trip. */
    String *uris = NULL;
    Cardinal count = 0;
    if (XmeParseUriList(raw, size, &uris, &count)) {
        assert(uris != NULL && count > 0 && count <= XM_URI_LIST_MAX_COUNT);
        assert(uris[count] == NULL);
        for (Cardinal i = 0; i < count; ++i) {
            assert(uris[i] != NULL && uris[i][0] != '\0');
            String path = XmeUriToLocalPath(uris[i]);
            if (path != NULL) {
                (void)strlen(path);
                XtFree(path);
            }
        }
        char *formatted = NULL;
        size_t formatted_len = 0;
        if (XmeFormatUriList((const String *)uris, count,
                             &formatted, &formatted_len)) {
            assert(formatted != NULL && formatted_len > 0);
            String *reparsed = NULL;
            Cardinal reparsed_count = 0;
            Boolean ok = XmeParseUriList(formatted, formatted_len,
                                         &reparsed, &reparsed_count);
            assert(ok && reparsed_count == count);
            XmeFreeUriList(reparsed, reparsed_count);
            XtFree(formatted);
        }
        XmeFreeUriList(uris, count);
    } else {
        assert(uris == NULL && count == 0);
    }

    /* 2. Direct single-URI local-path decoding on a NUL-terminated copy. */
    char *zstr = (char *)malloc(size + 1U);
    if (!zstr)
        abort();
    if (size)
        memcpy(zstr, data, size);
    zstr[size] = '\0';
    String direct_path = XmeUriToLocalPath(zstr);
    if (direct_path != NULL) {
        (void)strlen(direct_path);
        XtFree(direct_path);
    }
    {
        String single[1] = { zstr };
        char *single_fmt = NULL;
        size_t single_len = 0;
        if (XmeFormatUriList((const String *)single, 1U, &single_fmt, &single_len)) {
            assert(single_fmt != NULL && single_len > 0 && single_len <= XM_URI_LIST_MAX_BYTES);
            String *reparsed = NULL;
            Cardinal reparsed_count = 0;
            Boolean ok = XmeParseUriList(single_fmt, single_len, &reparsed, &reparsed_count);
            assert(ok && reparsed_count == 1U && strcmp(reparsed[0], zstr) == 0);
            XmeFreeUriList(reparsed, reparsed_count);
            XtFree(single_fmt);
        } else {
            assert(single_fmt == NULL && single_len == 0);
        }
    }
    free(zstr);

    /* 3. PNG payload validator on the exact raw byte slice. */
    Dimension png_w = 0, png_h = 0;
    if (XmeValidatePngData(raw, size, &png_w, &png_h)) {
        assert(png_w > 0 && png_w <= XM_PNG_MAX_DIMENSION);
        assert(png_h > 0 && png_h <= XM_PNG_MAX_DIMENSION);
    } else {
        assert(png_w == 0 && png_h == 0);
    }

    free(raw);
    return 0;
}
