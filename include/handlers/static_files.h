#ifndef HANDLERS_STATIC_FILES_H
#define HANDLERS_STATIC_FILES_H

// Answers a request for the file at `path`, relative to the working directory:
// 200 with the file sent in BUFFER_SIZE chunks, or 404 if it can't be opened
// or its path could leave the working directory (absolute, or with "..").
void static_files_serve(int client_fd, const char *path);

#endif
