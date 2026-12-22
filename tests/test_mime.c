// Tests for http/mime.c: the Content-Type of a file, from its extension

#include "http/mime.h"
#include "test.h"

// The "MIME detection" table in Docs.md, and a few more
static const struct {
    const char *path;
    const char *type;
} CASES[] = {
    { "index.html",        "text/html; charset=UTF-8"  },
    { "pages/status.html", "text/html; charset=UTF-8"  },
    { "old.htm",           "text/html; charset=UTF-8"  },
    { "styles.css",        "text/css; charset=UTF-8"   },
    { "data.json",         "application/json"          },
    { "samples/chip.png",  "image/png"                 },
    { "samples/notes.txt", "text/plain; charset=UTF-8" }, // .txt is not in the table
    { "assets/site.js",    "text/plain; charset=UTF-8" }, // .js is not in the table
    { "archive.tar.gz",    "text/plain; charset=UTF-8" }, // only the last dot counts
    { "PHOTO.PNG",         "text/plain; charset=UTF-8" }, // case-sensitive
    { "README",            "text/plain; charset=UTF-8" }, // no extension
    { "v1.2/notes",        "text/plain; charset=UTF-8" }, // the dot belongs to a folder
    { "v1.2/page.html",    "text/html; charset=UTF-8"  }, // the last dot, not the first
    { "",                  "text/plain; charset=UTF-8" },
};

int main(void) {
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        CHECK_STR(mime_type_from_path(CASES[i].path), CASES[i].type);
    }
    return TEST_REPORT();
}
