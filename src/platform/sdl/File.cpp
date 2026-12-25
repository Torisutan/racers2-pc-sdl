// File.cpp -- PlatformFile.h with SDL3. Port only.
#include "PlatformFile.h"
#include <SDL3/SDL.h>
#ifdef SDL_PLATFORM_WINDOWS
#include <direct.h>
#else
#include <unistd.h>
#endif

const int MAX_PATH_LENGTH = 1024;

#ifndef SDL_PLATFORM_WINDOWS
struct sFolderSearch {
    char  *name;      // replaced by the spelling in the folder
    size_t length;
};

static SDL_EnumerationResult SDLCALL CompareName(void *data, const char *, const char *name)
{
    sFolderSearch *search = (sFolderSearch *)data;
    if (SDL_strlen(name) != search->length || SDL_strncasecmp(name, search->name, search->length) != 0)
        return SDL_ENUM_CONTINUE;
    SDL_memcpy(search->name, name, search->length);
    return SDL_ENUM_SUCCESS;
}

// Gives every part of the path the upper and lower case it has on the disk, up to the first part that does not exist.
static void CorrectCase(char *path)
{
    char *name = path;
    while (*name == '/')
        name++;
    while (*name) {
        char *end = SDL_strchr(name, '/');
        if (end)
            *end = 0;
        if (!SDL_GetPathInfo(path, 0)) {
            sFolderSearch search = { name, SDL_strlen(name) };
            char folder[MAX_PATH_LENGTH];
            size_t length = name - path;
            SDL_memcpy(folder, path, length);
            folder[length] = 0;
            SDL_EnumerateDirectory(length ? folder : ".", CompareName, &search);
            if (!SDL_GetPathInfo(path, 0)) {
                if (end)
                    *end = '/';
                return;
            }
        }
        if (end == 0)
            return;
        *end = '/';
        name = end + 1;
    }
}
#endif

// The system's spelling of a path of the game. 0 if it is too long.
static int GetSystemPath(const char *path, char *result)
{
    if (SDL_strlcpy(result, path, MAX_PATH_LENGTH) >= MAX_PATH_LENGTH)
        return 0;
#ifndef SDL_PLATFORM_WINDOWS
    for (char *p = result; *p; p++)
        if (*p == '\\')
            *p = '/';
    if (!SDL_GetPathInfo(result, 0))
        CorrectCase(result);
#endif
    return 1;
}

// A cPlatformFile is an SDL_IOStream.
cPlatformFile *PlatformOpenFile(const char *path, ePlatformFileMode mode)
{
    char name[MAX_PATH_LENGTH];
    if (!GetSystemPath(path, name))
        return 0;
    if (mode == FILE_MODE_READ)
        return (cPlatformFile *)SDL_IOFromFile(name, "rb");
    if (mode == FILE_MODE_UPDATE && SDL_GetPathInfo(name, 0))
        return (cPlatformFile *)SDL_IOFromFile(name, "r+b");
    return (cPlatformFile *)SDL_IOFromFile(name, "w+b");
}

int PlatformCloseFile(cPlatformFile *file)
{
    return file != 0 && SDL_CloseIO((SDL_IOStream *)file);
}

int PlatformReadFile(cPlatformFile *file, void *data, int size)
{
    if (file == 0 || data == 0 || size <= 0)
        return 0;
    return (int)SDL_ReadIO((SDL_IOStream *)file, data, size);
}

int PlatformWriteFile(cPlatformFile *file, const void *data, int size)
{
    if (file == 0 || data == 0 || size <= 0)
        return 0;
    return (int)SDL_WriteIO((SDL_IOStream *)file, data, size);
}

int PlatformSeekFile(cPlatformFile *file, int offset, ePlatformSeek from)
{
    static const SDL_IOWhence whence[] = { SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR, SDL_IO_SEEK_END };
    return file ? (int)SDL_SeekIO((SDL_IOStream *)file, offset, whence[from]) : -1;
}

int PlatformFileSize(cPlatformFile *file)
{
    return file ? (int)SDL_GetIOSize((SDL_IOStream *)file) : -1;
}

int PlatformPathExists(const char *path)
{
    char name[MAX_PATH_LENGTH];
    return GetSystemPath(path, name) && SDL_GetPathInfo(name, 0);
}

int PlatformCreateFolder(const char *path)
{
    char name[MAX_PATH_LENGTH];
    return GetSystemPath(path, name) && SDL_CreateDirectory(name);
}

int PlatformParentFolder()
{
#ifdef SDL_PLATFORM_WINDOWS
    return _chdir("..") == 0;
#else
    return chdir("..") == 0;
#endif
}

int PlatformDocumentsFolder(char *path, int size)
{
    const char *folder = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    if (folder == 0)
        folder = SDL_GetUserFolder(SDL_FOLDER_HOME);
    if (folder == 0 || (int)SDL_strlcpy(path, folder, size) >= size)
        return 0;
    size_t length = SDL_strlen(path);
    if (length > 1 && (path[length - 1] == '/' || path[length - 1] == '\\'))
        path[length - 1] = 0;
    return 1;
}
