#ifndef HARNESS_CDIMAGE_H
#define HARNESS_CDIMAGE_H

#include <stddef.h>

// Read-only access to files stored in an ISO9660 CD image.
//
// Supported image formats:
//  - plain ISO images (2048 bytes per sector)
//  - raw "BIN" images (2352 bytes per sector, MODE1 or MODE2 form 1 data track)
//
// The GOG and Steam releases of Carmageddon ship the original CD as a raw image
// (GAME.GOG / SPLAT.GOG next to a cue sheet named GAME.DAT / SPLAT.DAT). Some files,
// such as the cutscenes, are only available inside that image.

typedef struct tCD_image tCD_image;

// Open a CD image. Returns NULL if the file can't be opened or isn't a recognised ISO9660 image.
tCD_image* CDImage_Open(const char* pathname);

void CDImage_Close(tCD_image* image);

// Read a whole file from the image into a newly malloc'ed buffer, which the caller must free.
// `path` is relative to the root of the image, for example "DATA/CUTSCENE/MIX_INTR.SMK".
// Both '/' and '\' are accepted as separators, and names are matched case-insensitively.
// Returns NULL if the file doesn't exist or can't be read.
void* CDImage_ReadFile(tCD_image* image, const char* path, size_t* size);

// Read a game file from the CD image shipped with the GOG and Steam releases, if there is one in the game directory.
// `path` is either relative to the game directory or an absolute path inside it, for example "DATA/CUTSCENE/MIX_INTR.SMK".
// The returned buffer must be freed by the caller. Returns NULL if there is no image or the file isn't in it.
void* CDImage_ReadGameFile(const char* path, size_t* size);

#endif
