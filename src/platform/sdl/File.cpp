// File.cpp -- PlatformFile.h with SDL3. Port only.
#include "PlatformFile.h"
#include <SDL3/SDL.h>
#include <string.h>
#ifdef SDL_PLATFORM_WINDOWS
#include <direct.h>
#else
#include <unistd.h>
#endif

// SDL is not built for Clang's memory sanitizer (tools/sanitize.sh), which takes what SDL has written for values never set.
#if defined(__has_feature)
#if __has_feature(memory_sanitizer)
#include <sanitizer/msan_interface.h>
#define MARK_AS_SET(data, size) __msan_unpoison(data, size)
#define MARK_STRING_AS_SET(text) __msan_unpoison_string(text)
#endif
#endif
#ifndef MARK_AS_SET
#define MARK_AS_SET(data, size)
#define MARK_STRING_AS_SET(text)
#endif

const int MAX_PATH_LENGTH = 1024;
static char sDataFolder[MAX_PATH_LENGTH];       // without a slash at the end; empty if none was chosen

// 0 if it does not fit.
static int CopyPath(char *result, const char *path, size_t size)
{
    size_t length = strlen(path);
    if (length >= size)
        return 0;
    memcpy(result, path, length + 1);
    return 1;
}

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
            char folder[MAX_PATH_LENGTH + 1];
            size_t length = (size_t)(name - path);
            SDL_memcpy(folder, path, length);
            folder[length] = '.';           // "/." and not "/", which SDL 3.2.10 cannot list
            folder[length + 1] = 0;
            SDL_EnumerateDirectory(folder, CompareName, &search);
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
    const size_t marker = sizeof(DATA_FOLDER) - 1;
    if (sDataFolder[0] && strncmp(path, DATA_FOLDER, marker) == 0) {
        const size_t length = strlen(sDataFolder);
        memcpy(result, sDataFolder, length);
        if (!CopyPath(result + length, path + marker, MAX_PATH_LENGTH - length))
            return 0;
    } else if (!CopyPath(result, path, MAX_PATH_LENGTH))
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

int PlatformSystemPath(const char *path, char *result, int size)
{
    char name[MAX_PATH_LENGTH];
    return size > 0 && GetSystemPath(path, name) && CopyPath(result, name, (size_t)size);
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
    const size_t read = SDL_ReadIO((SDL_IOStream *)file, data, (size_t)size);
    MARK_AS_SET(data, read);
    return (int)read;
}

int PlatformWriteFile(cPlatformFile *file, const void *data, int size)
{
    if (file == 0 || data == 0 || size <= 0)
        return 0;
    return (int)SDL_WriteIO((SDL_IOStream *)file, data, (size_t)size);
}

int PlatformFlushFile([[maybe_unused]] cPlatformFile *file)
{
#ifdef SDL_PLATFORM_WINDOWS
    return 1;               // SDL gives everything to the system at once. SDL_FlushIO would wait for the disk
#else
    return file != 0 && SDL_FlushIO((SDL_IOStream *)file);
#endif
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

// Behind the last slash
static char *FindName(char *path)
{
    char *name = path;
    for (char *p = path; *p; p++)
#ifdef SDL_PLATFORM_WINDOWS
        if (*p == '\\' || *p == '/' || *p == ':')
#else
        if (*p == '/')
#endif
            name = p + 1;
    return name;
}

int PlatformUseFolder(const char *path)
{
    char folder[MAX_PATH_LENGTH];
    SDL_PathInfo info;
    if (!CopyPath(folder, path, sizeof(folder)) || !SDL_GetPathInfo(folder, &info))
        return 0;
    MARK_AS_SET(&info, sizeof(info));
    if (info.type != SDL_PATHTYPE_DIRECTORY) {
        char *name = FindName(folder);
        if (name == folder)
            return 1;           // a file in the current folder
        *name = 0;
    }
#ifdef SDL_PLATFORM_WINDOWS
    wchar_t *wide = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", folder, SDL_strlen(folder) + 1);
    const bool done = wide && _wchdir(wide) == 0;
    SDL_free(wide);
    return done;
#else
    return chdir(folder) == 0;
#endif
}

int PlatformCurrentFolder(char *path, int size)
{
    char *folder = SDL_GetCurrentDirectory();
    if (folder == 0)
        return 0;
    MARK_STRING_AS_SET(folder);
    const bool fits = size > 0 && CopyPath(path, folder, (size_t)size);
    SDL_free(folder);
    return fits;
}

static void RemoveLastSlash(char *path)
{
    const size_t length = strlen(path);
    if (length > 1 && (path[length - 1] == '/' || path[length - 1] == '\\'))
        path[length - 1] = 0;
}

int PlatformProgramFolder(char *path, int size)
{
    const char *base = SDL_GetBasePath();
    if (base == 0 || size <= 0)
        return 0;
    MARK_STRING_AS_SET(base);
#ifdef SDL_PLATFORM_LINUX
    // An AppImage is unpacked or mounted somewhere below /tmp. Programs started by another AppImage have its variables too, hence the look at APPDIR.
    const char *image = PlatformEnvironment("APPIMAGE"), *inside = PlatformEnvironment("APPDIR");
    const size_t length = inside ? strlen(inside) : 0;
    if (image && length > 1 && strncmp(base, inside, length) == 0 && (base[length] == '/' || inside[length - 1] == '/')) {
        if (!CopyPath(path, image, (size_t)size))
            return 0;
        *FindName(path) = 0;
        return *path != 0;
    }
#endif
#ifdef SDL_PLATFORM_MACOS
    // SDL names a folder in the application, "Name.app/Contents/Resources/". Nobody would put files there.
    const char *contents = strstr(base, ".app/Contents/");
    if (contents) {
        if (!CopyPath(path, base, (size_t)size))
            return 0;
        path[contents - base] = 0;
        *FindName(path) = 0;
        return *path != 0;
    }
#endif
    return CopyPath(path, base, (size_t)size);
}

int PlatformSetDataFolder(const char *path)
{
    // The current folder may change later, so what is kept is the whole path, which the system gives for the current folder.
    char before[MAX_PATH_LENGTH], folder[MAX_PATH_LENGTH];
    if (!*path || !SDL_CreateDirectory(path) || !PlatformCurrentFolder(before, sizeof(before)) || !PlatformUseFolder(path))
        return 0;
    const bool known = PlatformCurrentFolder(folder, sizeof(folder)) != 0;
    if (!PlatformUseFolder(before) || !known)
        return 0;
    RemoveLastSlash(folder);
    return CopyPath(sDataFolder, folder, sizeof(sDataFolder));
}

int PlatformHasDataFolder()
{
    return sDataFolder[0] != 0;
}

int PlatformDataFolder(char *path, int size)
{
    return sDataFolder[0] && size > 0 && CopyPath(path, sDataFolder, (size_t)size);
}

const char *PlatformEnvironment(const char *name)
{
    const char *value = SDL_getenv(name);
    if (value == 0)
        return 0;
    MARK_STRING_AS_SET(value);
    return value;
}

int PlatformUserFolder(char *path, int size)
{
    const char *folder = SDL_GetUserFolder(SDL_FOLDER_HOME);
    if (folder == 0 || size <= 0)
        return 0;
    MARK_STRING_AS_SET(folder);
    if (!CopyPath(path, folder, (size_t)size))
        return 0;
    RemoveLastSlash(path);
    return 1;
}

int PlatformDocumentsFolder(char *path, int size)
{
    const char *folder = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    if (folder == 0)
        folder = SDL_GetUserFolder(SDL_FOLDER_HOME);
    if (folder == 0 || size <= 0)
        return 0;
    MARK_STRING_AS_SET(folder);
    if (!CopyPath(path, folder, (size_t)size))
        return 0;
    RemoveLastSlash(path);
    return 1;
}
