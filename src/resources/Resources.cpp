#include "Resources.h"
#include "filelist.h"
#include "fs/FSUtils.h"
#include "game/Theme.h"
#include "utils/AsyncExecutor.h"
#include <gui/GuiImageData.h>
#include <gui/GuiSound.h>
#include <malloc.h>
#include <string.h>
#include <string>

#include "utils/logger.h"
#include <cctype>
#include <chrono>
#include <dirent.h>
#include <future>
#include <iostream>
#include <strings.h>
#include <thread>


Resources *Resources::instance = nullptr;

namespace {
    //! your own theme's images: lower-case resource name ("background.png") -> file in memory
    std::map<std::string, std::pair<uint8_t *, uint32_t>> userFiles;
    constexpr uint32_t USER_IMAGE_MAX = 8 * 1024 * 1024;

    std::string lowerName(const char *name) {
        std::string out = name != nullptr ? name : "";
        for (char &c : out) {
            c = (char) tolower((unsigned char) c);
        }
        return out;
    }

    const std::pair<uint8_t *, uint32_t> *userFile(const char *name) {
        auto itr = userFiles.find(lowerName(name));
        return itr != userFiles.end() ? &itr->second : nullptr;
    }
} // namespace

void Resources::LoadUserImages(const char *path) {
    DIR *dir = opendir(path);
    if (dir == nullptr) {
        return;
    }
    while (struct dirent *entry = readdir(dir)) {
        std::string name = entry->d_name;
        size_t dot       = name.rfind('.');
        if (name.empty() || name[0] == '.' || dot == std::string::npos) {
            continue;
        }
        std::string ext = lowerName(name.substr(dot + 1).c_str());
        if (ext != "png" && ext != "jpg" && ext != "jpeg") {
            continue;
        }
        //! the built-in images are all .png: "background.jpg" replaces "background.png"
        std::string key  = lowerName(name.substr(0, dot).c_str()) + ".png";
        std::string base = key.compare(0, 5, "dark_") == 0 ? key.substr(5) : key;
        if (!HasFile(base.c_str())) {
            DEBUG_FUNCTION_LINE("Your theme: %s is not the name of an image of launchiine, ignored", name.c_str());
            continue;
        }
        std::string full  = std::string(path) + "/" + name;
        uint8_t *buffer   = nullptr;
        uint32_t filesize = 0;
        if (FSUtils::LoadFileToMem(full.c_str(), &buffer, &filesize) < 0 || buffer == nullptr) {
            continue;
        }
        if (filesize == 0 || filesize > USER_IMAGE_MAX) {
            DEBUG_FUNCTION_LINE("Your theme: %s is empty or bigger than 8 MB, ignored", name.c_str());
            free(buffer);
            continue;
        }
        auto old = userFiles.find(key);
        if (old != userFiles.end()) {
            free(old->second.first); // background.png and background.jpg: the last one read
        }
        userFiles[key] = {buffer, filesize};
        DEBUG_FUNCTION_LINE("Your theme: %s (%u bytes)", name.c_str(), filesize);
    }
    closedir(dir);
}

bool Resources::HasUserFile(const char *filename) {
    return userFile(filename) != nullptr;
}

void Resources::Clear() {
    for (int32_t i = 0; RecourceList[i].filename != nullptr; ++i) {
        if (RecourceList[i].CustomFile) {
            free(RecourceList[i].CustomFile);
            RecourceList[i].CustomFile = nullptr;
        }

        if (RecourceList[i].CustomFileSize != 0)
            RecourceList[i].CustomFileSize = 0;
    }

    for (auto &file : userFiles) {
        free(file.second.first);
    }
    userFiles.clear();

    if (instance)
        delete instance;

    instance = nullptr;
}

bool Resources::LoadFiles(const char *path) {
    if (!path)
        return false;

    bool result = false;
    Clear();

    for (int32_t i = 0; RecourceList[i].filename != nullptr; ++i) {
        std::string fullpath(path);
        fullpath += "/";
        fullpath += RecourceList[i].filename;

        uint8_t *buffer   = nullptr;
        uint32_t filesize = 0;

        FSUtils::LoadFileToMem(fullpath.c_str(), &buffer, &filesize);

        RecourceList[i].CustomFile     = buffer;
        RecourceList[i].CustomFileSize = (uint32_t) filesize;
        result |= (buffer != 0);
    }

    return result;
}

bool Resources::HasFile(const char *filename) {
    for (int32_t i = 0; RecourceList[i].filename != nullptr; ++i) {
        if (strcasecmp(filename, RecourceList[i].filename) == 0) {
            return true;
        }
    }
    return false;
}

//! GetFile, GetFileSize and GetImageData give the dark theme's variant of an image
//! (dark_<name>) when there is one, see Theme
const uint8_t *Resources::GetFile(const char *requested) {
    std::string themed   = Theme::resourceName(requested);
    const char *filename = themed.c_str();
    if (auto *user = userFile(filename)) {
        return user->first;
    }
    for (int32_t i = 0; RecourceList[i].filename != nullptr; ++i) {
        if (strcasecmp(filename, RecourceList[i].filename) == 0) {
            return (RecourceList[i].CustomFile ? RecourceList[i].CustomFile : RecourceList[i].DefaultFile);
        }
    }

    return nullptr;
}

uint32_t Resources::GetFileSize(const char *requested) {
    std::string themed   = Theme::resourceName(requested);
    const char *filename = themed.c_str();
    if (auto *user = userFile(filename)) {
        return user->second;
    }
    for (int32_t i = 0; RecourceList[i].filename != nullptr; ++i) {
        if (strcasecmp(filename, RecourceList[i].filename) == 0) {
            return (RecourceList[i].CustomFile ? RecourceList[i].CustomFileSize : RecourceList[i].DefaultFileSize);
        }
    }
    return 0;
}

GuiImageData *Resources::GetImageData(const char *requested) {
    if (!instance)
        instance = new Resources;
    std::string themed   = Theme::resourceName(requested);
    const char *filename = themed.c_str();

    std::map<std::string, std::pair<uint32_t, GuiImageData *>>::iterator itr = instance->imageDataMap.find(std::string(filename));
    if (itr != instance->imageDataMap.end()) {
        itr->second.first++;
        return itr->second.second;
    }

    if (auto *user = userFile(filename)) {
        GuiImageData *image                                  = new GuiImageData(user->first, user->second);
        instance->imageDataMap[std::string(filename)].first  = 1;
        instance->imageDataMap[std::string(filename)].second = image;
        return image;
    }

    for (int32_t i = 0; RecourceList[i].filename != nullptr; ++i) {
        if (strcasecmp(filename, RecourceList[i].filename) == 0) {
            const uint8_t *buff = RecourceList[i].CustomFile ? RecourceList[i].CustomFile : RecourceList[i].DefaultFile;
            const uint32_t size = RecourceList[i].CustomFile ? RecourceList[i].CustomFileSize : RecourceList[i].DefaultFileSize;

            if (buff == nullptr)
                return nullptr;

            GuiImageData *image                                  = new GuiImageData(buff, size);
            instance->imageDataMap[std::string(filename)].first  = 1;
            instance->imageDataMap[std::string(filename)].second = image;

            return image;
        }
    }

    return nullptr;
}

void Resources::RemoveImageData(GuiImageData *image) {
    std::map<std::string, std::pair<uint32_t, GuiImageData *>>::iterator itr;

    for (itr = instance->imageDataMap.begin(); itr != instance->imageDataMap.end(); itr++) {
        if (itr->second.second == image) {
            itr->second.first--;

            if (itr->second.first == 0) {
                AsyncExecutor::pushForDelete(itr->second.second);

                instance->imageDataMap.erase(itr);
            }
            break;
        }
    }
}

GuiSound *Resources::GetSound(const char *filename) {
    if (!instance)
        instance = new Resources;

    std::map<std::string, std::pair<uint32_t, GuiSound *>>::iterator itr = instance->soundDataMap.find(std::string(filename));
    if (itr != instance->soundDataMap.end()) {
        itr->second.first++;
        return itr->second.second;
    }

    for (int32_t i = 0; RecourceList[i].filename != nullptr; ++i) {
        if (strcasecmp(filename, RecourceList[i].filename) == 0) {
            const uint8_t *buff = RecourceList[i].CustomFile ? RecourceList[i].CustomFile : RecourceList[i].DefaultFile;
            const uint32_t size = RecourceList[i].CustomFile ? RecourceList[i].CustomFileSize : RecourceList[i].DefaultFileSize;

            if (buff == nullptr)
                return nullptr;

            GuiSound *sound                                      = new GuiSound(buff, size);
            instance->soundDataMap[std::string(filename)].first  = 1;
            instance->soundDataMap[std::string(filename)].second = sound;

            return sound;
        }
    }

    return nullptr;
}

void Resources::RemoveSound(GuiSound *sound) {
    std::map<std::string, std::pair<uint32_t, GuiSound *>>::iterator itr;

    for (itr = instance->soundDataMap.begin(); itr != instance->soundDataMap.end(); itr++) {
        if (itr->second.second == sound) {
            itr->second.first--;

            if (itr->second.first == 0) {
                AsyncExecutor::pushForDelete(itr->second.second);
                instance->soundDataMap.erase(itr);
            }
            break;
        }
    }
}
