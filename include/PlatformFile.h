#ifndef LR2_PLATFORMFILE_H
#define LR2_PLATFORMFILE_H

// Files and folders, for the game code. Port only; implemented in src/platform/sdl/File.cpp.
//
// Paths are the game's own: backslashes or slashes, and upper and lower case need not be those of the file, also on systems
// that tell them apart. They are UTF-8. A file that is 0 is allowed everywhere and fails.

struct cPlatformFile;
enum ePlatformFileMode {
    FILE_MODE_READ,
    FILE_MODE_WRITE,     // read and write; empties the file or creates it
    FILE_MODE_UPDATE     // read and write; keeps what is in the file or creates it
};
enum ePlatformSeek { SEEK_FROM_START, SEEK_FROM_HERE, SEEK_FROM_END };

cPlatformFile *PlatformOpenFile(const char *path, ePlatformFileMode mode);
int  PlatformCloseFile(cPlatformFile *file);                                  // 0 = what was written may be lost
int  PlatformReadFile(cPlatformFile *file, void *data, int size);             // bytes read
int  PlatformWriteFile(cPlatformFile *file, const void *data, int size);      // bytes written
int  PlatformFlushFile(cPlatformFile *file);                                  // what was written survives a crash of the program
int  PlatformSeekFile(cPlatformFile *file, int offset, ePlatformSeek from);   // the new position, -1 = failed
int  PlatformFileSize(cPlatformFile *file);                                   // -1 = failed

int  PlatformPathExists(const char *path);            // a file or a folder
int  PlatformParentFolder();                          // makes the parent of the current folder the current one
int  PlatformUseFolder(const char *path);             // makes this folder, or that of this file, the current one. In the system's own spelling
int  PlatformProgramFolder(char *path, int size);     // where the program is, or its AppImage or application of macOS. In the system's own spelling, with a slash at the end. 0 if it is not known or does not fit
int  PlatformCreateFolder(const char *path);          // 1 also if it is there already

int  PlatformCurrentFolder(char *path, int size);     // where paths without a folder begin, for messages. 0 if it is not known or does not fit

// A folder that takes everything the program writes for the user: saved games, settings, photos, the log of a crash. It is made if it is missing. A path
// with DATA_FOLDER at its start then lies in it. So the folder may have a long path, for which the fixed buffers of the game have no room.
#define DATA_FOLDER "<data>"
int  PlatformSetDataFolder(const char *path);         // in the system's own spelling. 0 = it cannot be used
int  PlatformHasDataFolder();
int  PlatformDataFolder(char *path, int size);        // in the system's own spelling. 0 if there is none or it does not fit

int  PlatformSystemPath(const char *path, char *result, int size);        // the system's spelling of a path of the game. 0 if it does not fit
int  PlatformUserFolder(char *path, int size);        // that of the user, without a slash at the end. 0 if it is not known or does not fit

const char *PlatformEnvironment(const char *name);    // a variable of the environment, 0 if it is not there

// The folder for the user's documents, without a slash at the end. 0 if there is none or it does not fit.
int  PlatformDocumentsFolder(char *path, int size);

#endif // LR2_PLATFORMFILE_H
