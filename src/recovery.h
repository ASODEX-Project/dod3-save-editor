/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 *
 * recovery.h -- keeping unsaved edits when the program is closed from under
 * the user (Zero cutting the window's close button, see mascot.h).
 *
 * Pure C++17, no Win32, no ImGui. The recovery file lists only the words the
 * user changed (offset, value as loaded, value now) plus the path of the
 * save they belong to. It is a small text file in a recovery folder (the
 * host picks it: %APPDATA%\dod3-save-editor\recovery). The PAYLOAD itself is
 * never written or touched by anything in here; restoring loads it
 * read-only and re-applies the edits in memory, and saving it later goes
 * through the editor's normal path (including the .bak copy).
 */
#pragma once

#include "save_format.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace dod3save {

struct RecoveryEdit {
    uint32_t offset = 0;
    uint32_t original = 0;   /* the word as it was when the file was loaded or last saved */
    uint32_t value = 0;      /* the unsaved edit */
};

struct Recovery {
    std::filesystem::path original_path;   /* the PAYLOAD the edits belong to */
    std::vector<RecoveryEdit> edits;
};

/* The recovery file inside `dir`. */
std::filesystem::path recovery_file(const std::filesystem::path& dir);

/* Writes `save`'s unsaved edits into `dir` (created if needed), through a
 * temporary file that then replaces any older recovery file. Returns true
 * when there is nothing to keep (not loaded, no unsaved edits: no file is
 * written) or the file was written; false when writing failed. */
bool recovery_write(const std::filesystem::path& dir, const SaveFile& save);

/* Reads and checks the recovery file; false when there is none or it is damaged. */
bool recovery_read(const std::filesystem::path& dir, Recovery& out);

/* Deletes the recovery file (when there is one). */
void recovery_remove(const std::filesystem::path& dir);

struct RecoveryResult {
    Error error = Error::None;   /* loading the original save */
    int applied = 0;             /* edits put back */
    int skipped = 0;             /* edits whose word differs from the file now: left alone */
};

/* Loads rec.original_path into `save` (read-only) and puts the edits back, leaving `save` dirty.
 * An edit is applied only while the word on disk still equals the value it was made from. */
RecoveryResult recovery_apply(const Recovery& rec, SaveFile& save);

}   // namespace dod3save
