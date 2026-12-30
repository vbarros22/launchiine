#pragma once

#include <map>
#include <stdint.h>
#include <string>

//! forward declaration
class GuiImageData;

class GuiSound;

class Resources {
public:
    static void Clear();

    static bool LoadFiles(const char *path);

    static bool HasFile(const char *filename);

    //! your own theme: the images in custom/theme/ (png / jpg, named like the built-in ones,
    //! "background.png" or "background.jpg"; "dark_<name>" only for the dark theme) are used
    //! instead of the built-in ones. Called once at start, before any image is loaded.
    static void LoadUserImages(const char *dir);

    //! an image of your own theme with this name (any case)
    static bool HasUserFile(const char *filename);

    static const uint8_t *GetFile(const char *filename);

    static uint32_t GetFileSize(const char *filename);

    static GuiImageData *GetImageData(const char *filename);

    static void RemoveImageData(GuiImageData *image);

    static GuiSound *GetSound(const char *filename);

    static void RemoveSound(GuiSound *sound);

private:
    static Resources *instance;

    Resources() {}

    ~Resources() {}

    std::map<std::string, std::pair<uint32_t, GuiImageData *>> imageDataMap;
    std::map<std::string, std::pair<uint32_t, GuiSound *>> soundDataMap;
};