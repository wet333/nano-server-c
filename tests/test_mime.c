// Tests for http/mime.c: the Content-Type of a file, from its extension

#include "http/mime.h"
#include "test.h"

// The "MIME detection" table in Docs.md, and the files of the demo site
static void test_from_path(void) {
    static const struct {
        const char *path;
        MimeType type;
    } CASES[] = {
        { "index.html",         MIME_TEXT_HTML        },
        { "pages/status.html",  MIME_TEXT_HTML        },
        { "old.htm",            MIME_TEXT_HTML        },
        { "styles.css",         MIME_TEXT_CSS         },
        { "data.json",          MIME_APPLICATION_JSON },
        { "samples/chip.png",   MIME_IMAGE_PNG        },
        { "samples/notes.txt",  MIME_TEXT_PLAIN       }, // .txt is not in the table
        { "archive.tar.gz",     MIME_TEXT_PLAIN       }, // only the last dot counts
        { "PHOTO.PNG",          MIME_TEXT_PLAIN       }, // case-sensitive
        { "README",             MIME_TEXT_PLAIN       }, // no extension
        { "v1.2/notes",         MIME_TEXT_PLAIN       }, // the dot belongs to a folder
        { "v1.2/page.html",     MIME_TEXT_HTML        }, // the last dot, not the first
        { "assets/site.js",     MIME_TEXT_PLAIN       }, // .js is not in the table
        { "",                   MIME_TEXT_PLAIN       },
    };

    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        CHECK_INT(mime_type_from_path(CASES[i].path), CASES[i].type);
    }
}

static void test_strings(void) {
    CHECK_STR(mime_type_string(MIME_TEXT_HTML), "text/html; charset=UTF-8");
    CHECK_STR(mime_type_string(MIME_TEXT_CSS), "text/css; charset=UTF-8");
    CHECK_STR(mime_type_string(MIME_TEXT_PLAIN), "text/plain; charset=UTF-8");
    CHECK_STR(mime_type_string(MIME_APPLICATION_JSON), "application/json");
    CHECK_STR(mime_type_string(MIME_IMAGE_PNG), "image/png");
}

int main(void) {
    test_from_path();
    test_strings();
    return TEST_REPORT();
}
