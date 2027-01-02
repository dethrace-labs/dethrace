#include "harness/cdimage.h"

#include "harness/config.h"
#include "harness/os.h"
#include "harness/trace.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ISO9660 (ECMA-119) reader, just enough to locate and read a file by its path.
// Only the primary volume descriptor is used: the names it contains are good enough for the 8.3 names of a DOS game CD.

#define ISO_SECTOR_SIZE 2048
#define RAW_SECTOR_SIZE 2352
#define FIRST_VOLUME_DESCRIPTOR_SECTOR 16
#define MAX_VOLUME_DESCRIPTORS 32

#define VD_TYPE_PRIMARY 1
#define VD_TYPE_TERMINATOR 255

#define DIR_RECORD_MIN_LENGTH 33
#define DIR_FLAG_DIRECTORY 0x02
#define DIR_FLAG_ASSOCIATED 0x04
#define DIR_FLAG_MULTI_EXTENT 0x80

struct tCD_image {
    FILE* f;
    // Size of one sector in the image file, and offset of the 2048 bytes of user data within it
    unsigned int sector_size;
    unsigned int data_offset;
    // Number of whole sectors in the image file
    unsigned long sector_count;
    unsigned long root_extent;
    unsigned long root_size;
};

typedef struct tDir_entry {
    unsigned long extent;
    unsigned long size;
    unsigned char flags;
} tDir_entry;

static const unsigned char raw_sector_sync[12] = { 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00 };

static unsigned long ReadLE32(const unsigned char* p) {
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

static unsigned int ReadLE16(const unsigned char* p) {
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8);
}

static int ReadSector(tCD_image* image, unsigned long lba, unsigned char* buffer) {
    unsigned long offset;

    if (lba > ((unsigned long)LONG_MAX - image->data_offset) / image->sector_size) {
        return 0;
    }
    offset = lba * image->sector_size + image->data_offset;
    if (fseek(image->f, (long)offset, SEEK_SET) != 0) {
        return 0;
    }
    return fread(buffer, ISO_SECTOR_SIZE, 1, image->f) == 1;
}

// Work out the sector layout by looking at the first volume descriptor
static int DetectSectorFormat(tCD_image* image) {
    unsigned char header[24];

    // Raw image: every sector starts with a sync pattern, followed by a header whose last byte is the sector mode
    if (fseek(image->f, (long)FIRST_VOLUME_DESCRIPTOR_SECTOR * RAW_SECTOR_SIZE, SEEK_SET) == 0
        && fread(header, sizeof(header), 1, image->f) == 1
        && memcmp(header, raw_sector_sync, sizeof(raw_sector_sync)) == 0) {
        image->sector_size = RAW_SECTOR_SIZE;
        switch (header[15]) {
        case 1:
            image->data_offset = 16;
            return 1;
        case 2:
            // MODE2 form 1: an 8 byte subheader comes before the data
            image->data_offset = 24;
            return 1;
        default:
            return 0;
        }
    }

    image->sector_size = ISO_SECTOR_SIZE;
    image->data_offset = 0;
    return 1;
}

static int CountSectors(tCD_image* image) {
    long file_size;

    if (fseek(image->f, 0, SEEK_END) != 0) {
        return 0;
    }
    file_size = ftell(image->f);
    if (file_size < 0) {
        return 0;
    }
    image->sector_count = (unsigned long)file_size / image->sector_size;
    return 1;
}

static int ReadPrimaryVolumeDescriptor(tCD_image* image) {
    unsigned char sector[ISO_SECTOR_SIZE];
    const unsigned char* root;
    int i;

    for (i = 0; i < MAX_VOLUME_DESCRIPTORS; i++) {
        if (!ReadSector(image, FIRST_VOLUME_DESCRIPTOR_SECTOR + i, sector)) {
            return 0;
        }
        if (memcmp(&sector[1], "CD001", 5) != 0 || sector[0] == VD_TYPE_TERMINATOR) {
            return 0;
        }
        if (sector[0] == VD_TYPE_PRIMARY) {
            if (ReadLE16(&sector[128]) != ISO_SECTOR_SIZE) {
                return 0;
            }
            root = &sector[156];
            image->root_extent = ReadLE32(&root[2]);
            image->root_size = ReadLE32(&root[10]);
            return 1;
        }
    }
    return 0;
}

// Compare a path component with the name of a directory record.
// Record names may have a ";version" suffix, and names without an extension may end in a '.'.
static int NameMatches(const char* component, size_t component_len, const unsigned char* name, size_t name_len) {
    size_t i;

    for (i = 0; i < name_len; i++) {
        if (name[i] == ';') {
            name_len = i;
            break;
        }
    }
    if (name_len > 0 && name[name_len - 1] == '.') {
        name_len--;
    }
    return name_len == component_len && strncasecmp(component, (const char*)name, name_len) == 0;
}

static int FindInDirectory(tCD_image* image, const tDir_entry* dir, const char* component, size_t component_len, tDir_entry* result) {
    unsigned char sector[ISO_SECTOR_SIZE];
    unsigned long sector_count;
    unsigned long s;
    unsigned int pos;
    unsigned int record_len;
    unsigned int name_len;

    // Directory records never cross a sector boundary, so the directory can be scanned one sector at a time
    sector_count = (dir->size + ISO_SECTOR_SIZE - 1) / ISO_SECTOR_SIZE;
    for (s = 0; s < sector_count; s++) {
        if (!ReadSector(image, dir->extent + s, sector)) {
            return 0;
        }
        pos = 0;
        while (pos + DIR_RECORD_MIN_LENGTH <= ISO_SECTOR_SIZE) {
            record_len = sector[pos];
            if (record_len == 0) {
                // The rest of this sector is padding
                break;
            }
            name_len = sector[pos + 32];
            if (record_len < DIR_RECORD_MIN_LENGTH || pos + record_len > ISO_SECTOR_SIZE || DIR_RECORD_MIN_LENGTH + name_len > record_len) {
                // Corrupt record
                return 0;
            }
            // Associated files (resource forks of Apple CDs) share their name with the actual file
            if (!(sector[pos + 25] & DIR_FLAG_ASSOCIATED) && NameMatches(component, component_len, &sector[pos + 33], name_len)) {
                result->extent = ReadLE32(&sector[pos + 2]);
                result->size = ReadLE32(&sector[pos + 10]);
                result->flags = sector[pos + 25];
                return 1;
            }
            pos += record_len;
        }
    }
    return 0;
}

static int FindEntry(tCD_image* image, const char* path, tDir_entry* result) {
    tDir_entry current;
    tDir_entry next;
    const char* end;
    size_t len;

    current.extent = image->root_extent;
    current.size = image->root_size;
    current.flags = DIR_FLAG_DIRECTORY;

    for (;;) {
        if (*path == '/' || *path == '\\') {
            // Only a directory can be followed by a separator
            if (!(current.flags & DIR_FLAG_DIRECTORY)) {
                return 0;
            }
            path++;
            continue;
        }
        if (*path == '\0') {
            break;
        }
        for (end = path; *end != '\0' && *end != '/' && *end != '\\'; end++) {
        }
        len = end - path;
        // The special "." and ".." entries are stored as the single bytes 0 and 1, so they never match a name
        if (!FindInDirectory(image, &current, path, len, &next)) {
            return 0;
        }
        current = next;
        path = end;
    }
    *result = current;
    return 1;
}

tCD_image* CDImage_Open(const char* pathname) {
    tCD_image* image;
    FILE* f;

    f = OS_fopen(pathname, "rb");
    if (f == NULL) {
        return NULL;
    }
    image = calloc(1, sizeof(tCD_image));
    if (image == NULL) {
        fclose(f);
        return NULL;
    }
    image->f = f;
    if (!DetectSectorFormat(image) || !CountSectors(image) || !ReadPrimaryVolumeDescriptor(image)) {
        LOG_WARN2("\"%s\" is not a supported CD image", pathname);
        CDImage_Close(image);
        return NULL;
    }
    return image;
}

void CDImage_Close(tCD_image* image) {
    if (image == NULL) {
        return;
    }
    fclose(image->f);
    free(image);
}

void* CDImage_ReadFile(tCD_image* image, const char* path, size_t* size) {
    tDir_entry entry;
    unsigned char* buffer;
    unsigned char sector[ISO_SECTOR_SIZE];
    unsigned long done;
    unsigned long chunk;
    unsigned long lba;

    if (!FindEntry(image, path, &entry)) {
        return NULL;
    }
    // Files larger than 4 GiB are split over several records, which a CD never needs
    if (entry.flags & (DIR_FLAG_DIRECTORY | DIR_FLAG_MULTI_EXTENT)) {
        return NULL;
    }
    // Don't trust the size of a corrupt record with a huge allocation: the file must fit in the image
    if (entry.extent > image->sector_count
        || entry.size / ISO_SECTOR_SIZE + (entry.size % ISO_SECTOR_SIZE != 0) > image->sector_count - entry.extent) {
        return NULL;
    }
    // Allocate at least one byte, so that an empty file can be told apart from an error
    buffer = malloc(entry.size != 0 ? entry.size : 1);
    if (buffer == NULL) {
        return NULL;
    }
    lba = entry.extent;
    for (done = 0; done < entry.size; done += chunk) {
        chunk = entry.size - done;
        if (chunk > ISO_SECTOR_SIZE) {
            chunk = ISO_SECTOR_SIZE;
        }
        if (!ReadSector(image, lba, sector)) {
            free(buffer);
            return NULL;
        }
        memcpy(buffer + done, sector, chunk);
        lba++;
    }
    *size = entry.size;
    return buffer;
}

// The GOG and Steam releases ship the CD image under a different name for each game
static const char* GameCDImageName(void) {
    switch (harness_game_info.mode) {
    case eGame_carmageddon:
        return "GAME.GOG";
    case eGame_splatpack:
        return "SPLAT.GOG";
    default:
        return NULL;
    }
}

void* CDImage_ReadGameFile(const char* path, size_t* size) {
    const char* image_name;
    char cwd[MAX_PATH];
    size_t cwd_len;
    tCD_image* image;
    void* data;

    image_name = GameCDImageName();
    if (image_name == NULL) {
        return NULL;
    }

    // The harness makes the game directory the working directory, and the game builds its paths from it
    // (see PDBuildAppPath), so the game directory mirrors the root of the CD.
    // Turn an absolute path inside the game directory into a path relative to the image root.
    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        cwd_len = strlen(cwd);
        if (cwd_len != 0 && strncmp(path, cwd, cwd_len) == 0 && (path[cwd_len] == '/' || path[cwd_len] == '\\')) {
            path += cwd_len;
        }
    }
    while (*path == '/' || *path == '\\') {
        path++;
    }

    image = CDImage_Open(image_name);
    if (image == NULL) {
        return NULL;
    }
    data = CDImage_ReadFile(image, path, size);
    CDImage_Close(image);
    if (data != NULL) {
        LOG_INFO3("Read \"%s\" from CD image \"%s\"", path, image_name);
    }
    return data;
}
