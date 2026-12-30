#include <algorithm>
#include <coreinit/cache.h>
#include <coreinit/mcp.h>
#include <coreinit/memexpheap.h>
#include <coreinit/memheap.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/userconfig.h>
#include <malloc.h>
#include <map>
#include <nn/acp/nn_acp_types.h>
#include <nn/acp/title.h>
#include <set>
#include <string.h>
#include <string>

#include "GameList.h"
#include "common/Paths.h"
#include "common/common.h"
#include "utils/AsyncExecutor.h"
#include "utils/TgaUtils.h"

#include "fs/FSUtils.h"
#include "utils/logger.h"

extern "C" int32_t ACPGetTitleMetaXmlByDevice(uint32_t titleIdUpper, uint32_t titleIdLower, ACPMetaXml *out, uint32_t device, uint32_t unk);

namespace {
    //! Size of the buffer handed to ACPGetTitleMetaXml. The struct in wut is smaller than
    //! what the system writes, so keep the generous size from the original code.
    constexpr uint32_t META_XML_BUFFER_SIZE = 0x4000;

    //! cafe.language: 0=ja 1=en 2=fr 3=de 4=it 5=es 6=zhs 7=ko 8=nl 9=pt 10=ru 11=zht
    int32_t getSystemLanguage() {
        static int32_t cachedLanguage = -1;
        if (cachedLanguage >= 0) {
            return cachedLanguage;
        }

        cachedLanguage = 1; // English as fallback
        int32_t handle = UCOpen();
        if (handle >= 0) {
            alignas(0x40) uint32_t language = 1;
            alignas(0x40) UCSysConfig config;
            memset(&config, 0, sizeof(config));
            strncpy(config.name, "cafe.language", sizeof(config.name) - 1);
            config.dataType = UC_DATATYPE_UNSIGNED_INT;
            config.dataSize = sizeof(language);
            config.data     = &language;
            if (UCReadSysConfig(handle, 1, &config) == 0 && language < 12) {
                cachedLanguage = (int32_t) language;
            }
            UCClose(handle);
        }
        DEBUG_FUNCTION_LINE("System language: %d", cachedLanguage);
        return cachedLanguage;
    }

    std::string fixedString(const char *str, size_t maxLen) {
        // the fields are fixed size arrays, never trust them to be terminated
        return std::string(str, strnlen(str, maxLen));
    }

    bool readTitleName(uint64_t titleId, std::string &outName, std::string &outLongName, std::string &outProductCode) {
        auto *meta = (ACPMetaXml *) memalign(0x40, META_XML_BUFFER_SIZE);
        if (!meta) {
            return false;
        }
        memset(meta, 0, META_XML_BUFFER_SIZE);

        //! the homebrew plugin only answers the ...ByDevice variant (that's what the Wii U Menu uses)
        int32_t acpResult = isHomebrewTitle(titleId)
                                    ? ACPGetTitleMetaXmlByDevice((uint32_t) (titleId >> 32), (uint32_t) titleId, meta, 0, 0)
                                    : ACPGetTitleMetaXml(titleId, meta);
        bool result       = false;
        if (acpResult >= 0) {
            const char *names[12] = {
                    meta->shortname_ja, meta->shortname_en, meta->shortname_fr,
                    meta->shortname_de, meta->shortname_it, meta->shortname_es,
                    meta->shortname_zhs, meta->shortname_ko, meta->shortname_nl,
                    meta->shortname_pt, meta->shortname_ru, meta->shortname_zht};
            const char *name = names[getSystemLanguage()];
            if (name[0] == '\0') {
                name = meta->shortname_en;
            }
            if (name[0] == '\0') {
                name = meta->shortname_ja;
            }
            if (name[0] != '\0') {
                outName = fixedString(name, sizeof(meta->shortname_en));
                result  = true;
            }

            const char *longNames[12] = {
                    meta->longname_ja, meta->longname_en, meta->longname_fr,
                    meta->longname_de, meta->longname_it, meta->longname_es,
                    meta->longname_zhs, meta->longname_ko, meta->longname_nl,
                    meta->longname_pt, meta->longname_ru, meta->longname_zht};
            const char *longName = longNames[getSystemLanguage()];
            if (longName[0] == '\0') {
                longName = meta->longname_en;
            }
            outLongName = fixedString(longName, sizeof(meta->longname_en));
            //! "WUP-P-AMKE/0001": product and company code, together they give the GameTDB id
            outProductCode      = fixedString(meta->product_code, sizeof(meta->product_code));
            std::string company = fixedString(meta->company_code, sizeof(meta->company_code));
            if (!company.empty()) {
                outProductCode += "/" + company;
            }
        }
        free(meta);
        return result;
    }

    constexpr const char *NAME_CACHE_DIR  = LAUNCHIINE_CACHE;
    constexpr const char *NAME_CACHE_FILE = LAUNCHIINE_CACHE "/names.txt";

    struct CachedName {
        std::string name;
        std::string longName;
        std::string productCode;
    };

    std::string sanitizeCacheField(const std::string &in) {
        std::string out = in;
        for (auto &c : out) {
            if (c == '\t' || c == '\n' || c == '\r') {
                c = ' ';
            }
        }
        return out;
    }

    //! "TITLEID\tshort name\tlong name\n" per line
    std::map<uint64_t, CachedName> loadNameCache() {
        std::map<uint64_t, CachedName> result;
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(NAME_CACHE_FILE, &buffer, &size) <= 0 || buffer == nullptr) {
            return result;
        }
        std::string text((const char *) buffer, size);
        free(buffer);

        size_t lineStart = 0;
        while (lineStart < text.size()) {
            size_t lineEnd = text.find('\n', lineStart);
            if (lineEnd == std::string::npos) {
                lineEnd = text.size();
            }
            std::string line = text.substr(lineStart, lineEnd - lineStart);
            lineStart        = lineEnd + 1;

            size_t tab1 = line.find('\t');
            size_t tab2 = tab1 == std::string::npos ? std::string::npos : line.find('\t', tab1 + 1);
            if (tab2 == std::string::npos) {
                continue;
            }
            uint64_t titleId = strtoull(line.substr(0, tab1).c_str(), nullptr, 16);
            if (titleId != 0) {
                //! 4th field (product code) is optional, older caches don't have it
                size_t tab3          = line.find('\t', tab2 + 1);
                std::string longName = line.substr(tab2 + 1, tab3 == std::string::npos ? std::string::npos : tab3 - tab2 - 1);
                std::string product  = tab3 == std::string::npos ? "" : line.substr(tab3 + 1);
                result[titleId]      = {line.substr(tab1 + 1, tab2 - tab1 - 1), longName, product};
            }
        }
        DEBUG_FUNCTION_LINE("Loaded %d cached names", (int) result.size());
        return result;
    }

    //! merges into what is on the SD card: titles missing from this start (a USB drive that
    //! wasn't ready) keep their entry
    void saveNameCache(const std::map<uint64_t, CachedName> &fresh) {
        std::map<uint64_t, CachedName> names = loadNameCache();
        for (auto &entry : fresh) {
            names[entry.first] = entry.second;
        }
        std::string text;
        char id[20];
        for (auto &entry : names) {
            snprintf(id, sizeof(id), "%016llX", (unsigned long long) entry.first);
            text += id;
            text += '\t';
            text += sanitizeCacheField(entry.second.name);
            text += '\t';
            text += sanitizeCacheField(entry.second.longName);
            text += '\t';
            text += sanitizeCacheField(entry.second.productCode);
            text += '\n';
        }
        FSUtils::CreateSubfolder(NAME_CACHE_DIR);
        if (FSUtils::saveBufferToFile(NAME_CACHE_FILE, (void *) text.data(), text.size()) != (int32_t) text.size()) {
            DEBUG_FUNCTION_LINE("Failed to save the name cache");
        } else {
            DEBUG_FUNCTION_LINE("Saved %d names to the cache", (int) names.size());
        }
    }

    //! Icon cache: reading ~190 iconTex.tga files from MLC/USB takes 6-7 s, one file on the
    //! SD card is much faster. Per entry: title id (8 bytes), size (4 bytes), sanitized TGA.
    constexpr const char *ICON_CACHE_FILE = LAUNCHIINE_CACHE "/icons.bin";
    constexpr uint32_t ICON_CACHE_MAGIC   = 0x4C494331; // "LIC1"

    std::map<uint64_t, std::vector<uint8_t>> loadIconCache() {
        std::map<uint64_t, std::vector<uint8_t>> result;
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(ICON_CACHE_FILE, &buffer, &size) <= 0 || buffer == nullptr) {
            return result;
        }
        auto read32 = [&](uint32_t pos) {
            return ((uint32_t) buffer[pos] << 24) | ((uint32_t) buffer[pos + 1] << 16) | ((uint32_t) buffer[pos + 2] << 8) | buffer[pos + 3];
        };
        if (size >= 4 && read32(0) == ICON_CACHE_MAGIC) {
            uint32_t pos = 4;
            while (pos + 12 <= size) {
                uint64_t titleId = ((uint64_t) read32(pos) << 32) | read32(pos + 4);
                uint32_t length  = read32(pos + 8);
                pos += 12;
                if (length == 0 || length > size - pos) {
                    break; // truncated file, keep what was complete
                }
                result[titleId].assign(buffer + pos, buffer + pos + length);
                pos += length;
            }
        }
        free(buffer);
        DEBUG_FUNCTION_LINE("Loaded %d cached icons", (int) result.size());
        return result;
    }

    //! merges into what is on the SD card, like the name cache
    void saveIconCache(const std::map<uint64_t, std::vector<uint8_t>> &fresh) {
        std::map<uint64_t, std::vector<uint8_t>> icons = loadIconCache();
        for (auto &entry : fresh) {
            icons[entry.first] = entry.second;
        }
        std::vector<uint8_t> data;
        size_t total = 4;
        for (auto const &x : icons) {
            total += 12 + x.second.size();
        }
        data.reserve(total);
        auto put32 = [&](uint32_t v) {
            data.push_back(v >> 24);
            data.push_back(v >> 16);
            data.push_back(v >> 8);
            data.push_back(v);
        };
        put32(ICON_CACHE_MAGIC);
        for (auto const &x : icons) {
            put32((uint32_t) (x.first >> 32));
            put32((uint32_t) x.first);
            put32(x.second.size());
            data.insert(data.end(), x.second.begin(), x.second.end());
        }
        FSUtils::CreateSubfolder(NAME_CACHE_DIR);
        if (FSUtils::saveBufferToFile(ICON_CACHE_FILE, data.data(), data.size()) != (int32_t) data.size()) {
            DEBUG_FUNCTION_LINE("Failed to save the icon cache");
        } else {
            DEBUG_FUNCTION_LINE("Saved %d icons to the cache (%d KB)", (int) icons.size(), (int) (data.size() / 1024));
        }
    }

    //! Loader thread: reads and sanitizes the icon. No GX2 calls here.
    bool readTitleIcon(uint64_t titleId, const std::string &metaDir, std::vector<uint8_t> &outTga) {
        std::string iconPath = metaDir + "/iconTex.tga";
        //! Own FSClient, never the shared devoptab one: the render thread reads splash
        //! screens through devoptab at the same time. Also the only way that works for the
        //! virtual homebrew files.
        std::vector<uint8_t> raw;
        if (!FSUtils::LoadFileRawFS(iconPath.c_str(), raw) || raw.empty()) {
            DEBUG_FUNCTION_LINE("%016llX: no icon file", titleId);
            return false;
        }
        uint32_t bufferSize = raw.size();
        uint8_t *buffer     = (uint8_t *) malloc(bufferSize);
        if (!buffer) {
            return false;
        }
        memcpy(buffer, raw.data(), bufferSize);

        //! (no MEMGetTotalFreeSizeForExpHeap here: walking the heap from this thread while
        //! others allocate is not safe)
        DEBUG_FUNCTION_LINE_VERBOSE("%016llX: icon %u bytes, type %u, %ux%u, %u bpp", titleId, bufferSize,
                                    bufferSize >= 18 ? buffer[2] : 0,
                                    bufferSize >= 18 ? (buffer[12] | (buffer[13] << 8)) : 0,
                                    bufferSize >= 18 ? (buffer[14] | (buffer[15] << 8)) : 0,
                                    bufferSize >= 18 ? buffer[16] : 0);

        bool valid = sanitizeTga(buffer, bufferSize, outTga);
        free(buffer);
        if (!valid) {
            DEBUG_FUNCTION_LINE("%016llX: unsupported or broken icon, skipped", titleId);
            outTga.clear();
            return false;
        }
        return true;
    }
} // namespace

GameList::GameList() = default;

GameList::~GameList() {
    //! MainWindow has already stopped and joined the loader at this point
    stopAsyncLoading = true;

    pendingLock.lock();
    pendingEvents.clear();
    pendingLock.unlock();
    renderQueue.clear();

    clear();
}

void GameList::clear() {
    lock();
    for (auto const &x : fullGameList) {
        if (x != nullptr) {
            if (x->imageData != nullptr) {
                AsyncExecutor::pushForDelete(x->imageData);
                x->imageData = nullptr;
            }
            delete x;
        }
    }
    fullGameList.clear();
    //! Clear memory of the vector completely
    std::vector<gameInfo *>().swap(fullGameList);
    unlock();
}

gameInfo *GameList::getGameInfo(uint64_t titleId) {
    gameInfo *result = nullptr;
    lock();
    for (auto &info : fullGameList) {
        if (titleId == info->titleId) {
            result = info;
            break;
        }
    }
    unlock();
    return result;
}

bool GameList::waitWhilePaused() {
    while (pausedLoading && !stopAsyncLoading) {
        OSSleepTicks(OSMillisecondsToTicks(20));
    }
    return !stopAsyncLoading;
}

void GameList::queueEvent(PendingEvent &&event) {
    pendingLock.lock();
    pendingEvents.push_back(std::move(event));
    pendingLock.unlock();
}

void GameList::pollEvents() {
    pendingLock.lock();
    for (auto &event : pendingEvents) {
        renderQueue.push_back(std::move(event));
    }
    pendingEvents.clear();
    pendingLock.unlock();

    //! Creating a texture costs a few ms (decode + convert), limit it per frame.
    //! None while paused (a title is being launched).
    constexpr int MAX_TEXTURES_PER_FRAME = 3;
    int texturesCreated                  = pausedLoading ? MAX_TEXTURES_PER_FRAME : 0;

    while (!renderQueue.empty()) {
        PendingEvent &event = renderQueue.front();
        if (!event.iconTga.empty() && texturesCreated >= MAX_TEXTURES_PER_FRAME) {
            break; // next frame
        }

        switch (event.type) {
            case PendingEvent::LIST_CHANGED:
                titleListChanged(this);
                break;
            case PendingEvent::TITLE_UPDATED: {
                gameInfo *info = event.info;
                if (event.hasName) {
                    info->name        = event.name;
                    info->longName    = event.longName;
                    info->productCode = event.productCode;
                }
                if (!event.iconTga.empty()) {
                    texturesCreated++;
                    if (info->imageData == nullptr) {
                        DEBUG_FUNCTION_LINE_VERBOSE("%016llX: creating texture", info->titleId);
                        auto *imageData = new GuiImageData(event.iconTga.data(), event.iconTga.size(), GX2_TEX_CLAMP_MODE_MIRROR);
                        if (imageData->getTexture() != nullptr) {
                            DEBUG_FUNCTION_LINE_VERBOSE("%016llX: texture ok", info->titleId);
                            info->imageData = imageData;
                        } else {
                            DEBUG_FUNCTION_LINE("%016llX: creating the texture failed", info->titleId);
                            delete imageData;
                        }
                    }
                }
                titleUpdated(info);
                break;
            }
        }
        renderQueue.pop_front();
    }
}

std::vector<MCPTitleListType> GameList::readMenuTitles(int32_t &systemCount) {
    systemCount = -1;
    std::vector<MCPTitleListType> titles;
    MCPError mcp = MCP_Open();
    if (mcp < 0) {
        DEBUG_FUNCTION_LINE("MCP_Open failed");
        return titles;
    }

    MCPError titleCount = MCP_TitleCount(mcp);
    if (titleCount < 0) {
        MCP_Close(mcp);
        return titles;
    }

    //! MCP_TitleList instead of MCP_TitleListByAppType: the Aroma homebrew_on_menu plugin
    //! appends the homebrew titles to MCP_TitleList only. It writes them after the real
    //! titles without checking the buffer size, so leave plenty of room.
    constexpr uint32_t HOMEBREW_RESERVE = 1024;
    titles.resize(titleCount + HOMEBREW_RESERVE);
    uint32_t realTitleCount = 0;
    MCPError err            = MCP_TitleList(mcp, &realTitleCount, titles.data(), titles.size() * sizeof(decltype(titles)::value_type));
    MCP_Close(mcp);
    if (err < 0) {
        DEBUG_FUNCTION_LINE("MCP_TitleList failed: %08X", err);
        titles.clear();
        return titles;
    }
    systemCount = titleCount;

    static const std::vector<MCPAppType> menuAppTypes{
            MCP_APP_TYPE_GAME,
            MCP_APP_TYPE_GAME_WII,
            MCP_APP_TYPE_SYSTEM_APPS,
            MCP_APP_TYPE_SYSTEM_SETTINGS,
            MCP_APP_TYPE_FRIEND_LIST,
            MCP_APP_TYPE_MIIVERSE,
            MCP_APP_TYPE_ESHOP,
            MCP_APP_TYPE_BROWSER,
            MCP_APP_TYPE_DOWNLOAD_MANAGEMENT,
            MCP_APP_TYPE_ACCOUNT_APPS,
    };
    titles.resize(std::min<uint32_t>(realTitleCount, titles.size()));
    titles.erase(std::remove_if(titles.begin(), titles.end(), [](const MCPTitleListType &t) {
                     return std::find(menuAppTypes.begin(), menuAppTypes.end(), t.appType) == menuAppTypes.end();
                 }),
                 titles.end());
    uint32_t homebrewCount = 0;
    for (auto &t : titles) {
        if (isHomebrewTitle(t.titleId)) {
            homebrewCount++;
        }
    }
    DEBUG_FUNCTION_LINE("MCP_TitleList: %u titles total, %u for the menu, %u homebrew", realTitleCount, (uint32_t) titles.size(), homebrewCount);
    return titles;
}

namespace {
    gameInfo *newGameInfo(const MCPTitleListType &title, const std::map<uint64_t, CachedName> &cache) {
        auto *info      = new gameInfo;
        info->titleId   = title.titleId;
        info->appType   = title.appType;
        info->gamePath  = title.path;
        info->name      = "<unknown>";
        info->imageData = nullptr;
        info->mcpInfo   = title;
        //! names from the last run, so the menu and search have them right away
        auto it = cache.find(info->titleId);
        if (it != cache.end()) {
            info->name        = it->second.name;
            info->longName    = it->second.longName;
            info->productCode = it->second.productCode;
        }
        return info;
    }
} // namespace

int32_t GameList::readGameList() {
    int32_t systemCount  = -1;
    auto titles          = readMenuTitles(systemCount);
    lastSystemTitleCount = systemCount;
    if (titles.empty()) {
        return 0;
    }

    auto cache = loadNameCache();
    std::vector<gameInfo *> newList;
    newList.reserve(titles.size());
    std::set<uint64_t> seen;
    for (auto &title_candidate : titles) {
        // the same title can show up in more than one list, keep the first one
        if (!seen.insert(title_candidate.titleId).second) {
            continue;
        }
        newList.push_back(newGameInfo(title_candidate, cache));
    }

    lock();
    fullGameList.swap(newList);
    int32_t cnt = fullGameList.size();
    unlock();

    // newList now holds the previous entries (normally none, load() only runs once)
    for (auto *old : newList) {
        delete old;
    }

    queueEvent(PendingEvent{PendingEvent::LIST_CHANGED});
    return cnt;
}

std::vector<gameInfo *> GameList::addNewTitles() {
    std::vector<gameInfo *> added;
    int32_t systemCount = -1;
    auto titles         = readMenuTitles(systemCount);
    if (systemCount < 0) {
        return added;
    }
    lastSystemTitleCount = systemCount;

    std::set<uint64_t> known;
    lock();
    for (auto *info : fullGameList) {
        known.insert(info->titleId);
    }
    unlock();

    auto cache = loadNameCache();
    for (auto &title : titles) {
        if (known.insert(title.titleId).second) {
            added.push_back(newGameInfo(title, cache));
        }
    }
    if (added.empty()) {
        return added;
    }
    lock();
    //! appended only: the GUI keeps pointers to the existing gameInfo objects
    fullGameList.insert(fullGameList.end(), added.begin(), added.end());
    unlock();
    DEBUG_FUNCTION_LINE("%d titles showed up after the start (USB drive late?), adding them", (int) added.size());
    queueEvent(PendingEvent{PendingEvent::LIST_CHANGED});
    return added;
}

void GameList::checkForNewTitles() {
    MCPError mcp = MCP_Open();
    if (mcp < 0) {
        return;
    }
    MCPError count = MCP_TitleCount(mcp);
    MCP_Close(mcp);
    if (count < 0 || count == lastSystemTitleCount) {
        return;
    }
    DEBUG_FUNCTION_LINE("System title count changed: %d -> %d", lastSystemTitleCount, count);
    auto added = addNewTitles();
    if (!added.empty()) {
        loadTitleDetails(0, &added);
    }
}

void GameList::loadTitleDetails(uint64_t priorityTitleId, const std::vector<gameInfo *> *only) {
    //! Take a snapshot so we don't hold the list lock while doing slow IO.
    //! The gameInfo pointers stay valid as long as the list is not cleared, which only
    //! happens in the destructor after this loader has stopped.
    struct Job {
        gameInfo *info;
        uint64_t titleId;
        std::string metaDir;
        std::string cachedName;
        std::string cachedLongName;
        std::string cachedProductCode;
    };
    std::vector<Job> jobs;
    lock();
    for (auto *info : only != nullptr ? *only : fullGameList) {
        jobs.push_back({info, info->titleId, metaDirectoryFor(info), info->name, info->longName, info->productCode});
    }
    unlock();

    //! Load the page that is on screen first, then spread outwards (next page, previous
    //! page, ...). The focus follows the selection and the order is the one on screen
    //! (setDisplayOrder), so flipping pages while loading moves the loader along.
    constexpr int32_t ICONS_PER_PAGE = 15;
    if (getFocusTitle() == 0) {
        setFocusTitle(priorityTitleId);
    }
    //! give the render thread a moment to sort the list and report the order
    for (int i = 0; i < 50 && getDisplayOrder().empty() && !stopAsyncLoading; i++) {
        OSSleepTicks(OSMillisecondsToTicks(10));
    }
    std::vector<bool> doneJob(jobs.size(), false);
    auto pickNextJob = [&]() -> int32_t {
        uint64_t focus = getFocusTitle();
        auto order     = getDisplayOrder();
        std::map<uint64_t, int32_t> slotOf;
        for (size_t i = 0; i < order.size(); i++) {
            slotOf[order[i]] = (int32_t) i;
        }
        //! titles missing in the order (not sorted yet) go behind everything, in list order
        auto slotFor = [&](size_t jobIndex) {
            auto it = slotOf.find(jobs[jobIndex].titleId);
            return it != slotOf.end() ? it->second : (int32_t) (order.size() + jobIndex);
        };
        auto focusIt      = slotOf.find(focus);
        int32_t focusPage = focusIt != slotOf.end() ? focusIt->second / ICONS_PER_PAGE : 0;
        int32_t best      = -1;
        int32_t bestScore = 0;
        for (size_t i = 0; i < jobs.size(); i++) {
            if (doneJob[i]) {
                continue;
            }
            int32_t slot = slotFor(i);
            int32_t page = slot / ICONS_PER_PAGE;
            int32_t diff = page - focusPage;
            //! same page first, then +1, -1, +2, -2, ... and within a page left to right
            int32_t rank  = diff == 0 ? 0 : (diff > 0 ? diff * 2 - 1 : -diff * 2);
            int32_t score = rank * ICONS_PER_PAGE + (slot % ICONS_PER_PAGE);
            if (best < 0 || score < bestScore) {
                best      = (int32_t) i;
                bestScore = score;
            }
        }
        return best;
    };

    std::map<uint64_t, CachedName> freshNames;
    bool cacheChanged = false;

    std::map<uint64_t, std::vector<uint8_t>> cachedIcons = loadIconCache();
    std::map<uint64_t, std::vector<uint8_t>> freshIcons;
    std::vector<bool> iconFromCache(jobs.size(), false);
    uint32_t iconCacheHits = 0;

    OSTime start     = OSGetTime();
    OSTime nameTicks = 0;
    OSTime iconTicks = 0;
    uint32_t iconsOk = 0;
    uint32_t cached  = 0;

    //! Pass 1: icons, around the visible page first. Reading a name through ACP costs
    //! ~130 ms (80% of the loading time), so titles with a cached name skip it here.
    for (int32_t next = pickNextJob(); next >= 0; next = pickNextJob()) {
        if (!waitWhilePaused()) {
            DEBUG_FUNCTION_LINE("Stop async title loading");
            return;
        }
        doneJob[next] = true;
        Job &job      = jobs[next];
        PendingEvent event{PendingEvent::TITLE_UPDATED};
        event.info = job.info;

        bool hasCachedName = job.cachedName != "<unknown>";
        if (hasCachedName) {
            cached++;
        } else {
            OSTime t0     = OSGetTime();
            event.hasName = readTitleName(job.titleId, event.name, event.longName, event.productCode);
            nameTicks += OSGetTime() - t0;
            if (event.hasName) {
                freshNames[job.titleId] = {event.name, event.longName, event.productCode};
                cacheChanged            = true;
            }
        }

        OSTime t1       = OSGetTime();
        bool hasIcon    = false;
        auto cachedIcon = cachedIcons.find(job.titleId);
        if (cachedIcon != cachedIcons.end()) {
            //! checked against the real file in the background (pass 3)
            event.iconTga       = cachedIcon->second;
            hasIcon             = true;
            iconFromCache[next] = true;
            iconCacheHits++;
        } else {
            hasIcon = readTitleIcon(job.titleId, job.metaDir, event.iconTga);
            if (hasIcon) {
                freshIcons[job.titleId] = event.iconTga;
            }
        }
        iconTicks += OSGetTime() - t1;
        if (hasIcon) {
            iconsOk++;
        }

        if (event.hasName || hasIcon) {
            queueEvent(std::move(event));
        }
    }

    DEBUG_FUNCTION_LINE("Icons done: %d titles in %lld ms (names %lld ms, icons %lld ms), %u icons (%u from the cache), %u cached names", (int) jobs.size(),
                        OSTicksToMilliseconds(OSGetTime() - start), OSTicksToMilliseconds(nameTicks),
                        OSTicksToMilliseconds(iconTicks), iconsOk, iconCacheHits, cached);
    firstPassDone = true;

    //! first run or new titles: save right away, so the next boot is fast even if a game is
    //! launched before the background checks below are done
    if (iconCacheHits < iconsOk) {
        //! (pass 3 replaces these copies with the real files)
        for (size_t i = 0; i < jobs.size(); i++) {
            auto it = cachedIcons.find(jobs[i].titleId);
            if (iconFromCache[i] && it != cachedIcons.end()) {
                freshIcons[jobs[i].titleId] = it->second;
            }
        }
        saveIconCache(freshIcons);
    }

    if (only != nullptr) {
        //! titles added after the start: their names and icons go into the caches, the
        //! background checks below are for the titles of the start
        if (!freshNames.empty()) {
            saveNameCache(freshNames);
        }
        DEBUG_FUNCTION_LINE("Added titles loaded: %d", (int) jobs.size());
        return;
    }

    //! a USB drive can still be listing its titles: add what showed up meanwhile
    checkForNewTitles();

    //! Pass 2: in the background, check the cached names (updates, console language change)
    for (auto &job : jobs) {
        if (job.cachedName == "<unknown>") {
            continue; // read in pass 1
        }
        if (!waitWhilePaused()) {
            DEBUG_FUNCTION_LINE("Stop async name refresh");
            return;
        }
        PendingEvent event{PendingEvent::TITLE_UPDATED};
        event.info = job.info;
        if (!readTitleName(job.titleId, event.name, event.longName, event.productCode)) {
            //! keep the cached name, it is still the best we have
            freshNames[job.titleId] = {job.cachedName, job.cachedLongName, job.cachedProductCode};
            continue;
        }
        freshNames[job.titleId] = {event.name, event.longName, event.productCode};
        DEBUG_FUNCTION_LINE_VERBOSE("%016llX %-12s appType %08X \"%s\"", job.titleId, event.productCode.c_str(), job.info->mcpInfo.appType, event.name.c_str());
        if (event.name != job.cachedName || event.longName != job.cachedLongName || event.productCode != job.cachedProductCode) {
            DEBUG_FUNCTION_LINE("%016llX renamed to \"%s\"", job.titleId, event.name.c_str());
            cacheChanged  = true;
            event.hasName = true;
            queueEvent(std::move(event));
        }
    }
    DEBUG_FUNCTION_LINE("Names refreshed after %lld ms", OSTicksToMilliseconds(OSGetTime() - start));

    //! titles missing from this start stay in the cache (saveNameCache merges): a USB drive
    //! that wasn't ready must not cost the next start a full reload of its names
    if (cacheChanged) {
        saveNameCache(freshNames);
    }

    //! Pass 3: in the background, compare the cached icons with the real files (a title or
    //! homebrew update can change its icon). A changed icon shows up on the next start.
    bool iconsChanged = cachedIcons.size() != (size_t) iconCacheHits;
    for (size_t i = 0; i < jobs.size(); i++) {
        if (!iconFromCache[i]) {
            continue;
        }
        if (!waitWhilePaused()) {
            DEBUG_FUNCTION_LINE("Stop async icon check");
            return;
        }
        std::vector<uint8_t> tga;
        if (!readTitleIcon(jobs[i].titleId, jobs[i].metaDir, tga)) {
            iconsChanged = true; // icon is gone, drop it from the cache
            continue;
        }
        if (tga != cachedIcons[jobs[i].titleId]) {
            DEBUG_FUNCTION_LINE("%016llX: icon changed", jobs[i].titleId);
            iconsChanged = true;
        }
        freshIcons[jobs[i].titleId] = std::move(tga);
    }
    DEBUG_FUNCTION_LINE("Icons checked after %lld ms", OSTicksToMilliseconds(OSGetTime() - start));
    if (iconsChanged) {
        saveIconCache(freshIcons);
    }
}

int32_t GameList::load(uint64_t priorityTitleId) {
    int32_t res = 0;
    if (!stopAsyncLoading) {
        lock();
        bool empty = fullGameList.empty();
        unlock();

        if (empty) {
            readGameList();
        }
        res              = size();
        OSTime loadStart = OSGetTime();
        loadTitleDetails(priorityTitleId);

        //! keep an eye on the title count for a while after the start: a USB drive that
        //! wasn't ready lists its titles late (seen up to ~1/4 of the library missing)
        constexpr int64_t WATCH_MS = 3 * 60 * 1000;
        while (!stopAsyncLoading && OSTicksToMilliseconds(OSGetTime() - loadStart) < WATCH_MS) {
            for (int i = 0; i < 20 && !stopAsyncLoading; i++) {
                OSSleepTicks(OSMillisecondsToTicks(100));
            }
            if (!waitWhilePaused()) {
                break;
            }
            checkForNewTitles();
        }
        res = size();
    }
    DEBUG_FUNCTION_LINE("Title loader finished (%d titles, stopped=%d)", res, (int) stopAsyncLoading);
    return res;
}
