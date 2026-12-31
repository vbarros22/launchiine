#include "GameDb.h"
#include "common/Paths.h"
#include "fs/FSUtils.h"
#include "utils/logger.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <coreinit/time.h>
#include <coreinit/userconfig.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <curl/curl.h>
#include <deque>
#include <functional>
#include <future>
#include <gd.h>
#include <map>
#include <mutex>
#include <nn/ac.h>
#include <set>
#include <sys/stat.h>
#include <thread>
#include <zlib.h>

namespace {
    constexpr const char *DIR_PATH    = LAUNCHIINE_CACHE;
    constexpr const char *COVER_DIR   = LAUNCHIINE_CACHE "/covers";
    constexpr const char *COVER3D_DIR = LAUNCHIINE_CACHE "/covers3d";
    //! the spine of a 3D box, in pixels next to a front of COVER_MAX_W (a Wii U case: 135 mm
    //! front, 17 mm spine; GameTDB's full covers: 768 + 96 px at 1080)
    constexpr int BOX_SPINE_W = 60;
    std::atomic<bool> boxes{true};         // the covers are always 3D boxes now
    std::set<std::string> fullMissing;     // "3d:<id>": no full cover on GameTDB (the front is used)
    std::set<std::string> newlyFound;      // keys GameTDB knows since this start: no old "no cover" for them
    std::atomic<bool> dbRefreshing{false}; // GameTDB's database is being downloaded
    std::set<std::string> deferred;        // covers to ask for again once the database is there
    bool lastDeferred = false;             // worker: the last cover waits for the database
    std::deque<std::string> fullUpgrades;  // "3d:<id>" shown from the front, full cover still to look for
    std::set<std::string> upgraded;        // "3d:<id>" whose full cover arrived (for takeUpgradedCovers)
    constexpr const char *CACHE_FILE = LAUNCHIINE_CACHE "/gamedb8.txt";
    constexpr const char *MANUAL_ZIP = LAUNCHIINE_CUSTOM "/wiiutdb.zip";
    constexpr const char *DB_URL     = "http://www.gametdb.com/wiiutdb.zip?LANG=";
    constexpr const char *COVER_URL  = "http://art.gametdb.com/wiiu/";
    //! Wii and GameCube games, for injects (Virtual Console titles made from a Wii/GC game)
    constexpr const char *WII_DB_URL    = "http://www.gametdb.com/wiitdb.zip?LANG=EN&FALLBACK=TRUE&WIIWARE=TRUE&GAMECUBE=TRUE";
    constexpr const char *WII_COVER_URL = "http://art.gametdb.com/wii/";
    //! the database changes slowly; look again for missing games after a week
    constexpr int64_t RECHECK_SECONDS = 7 * 24 * 60 * 60;

    std::mutex lock;
    std::condition_variable wake;
    std::map<std::string, GameDb::Info> infos;
    std::set<std::string> wantedIds;
    std::map<std::string, std::string> wantedNames; // key -> title name (matched when the id is unknown)
    //! covers in memory, the most recently used at the back
    //! at least the covers MainWindow prefetches (this page and the two next to it, 3 x 15):
    //! with fewer, the prefetch pushed its own first covers out again and every page change
    //! read the same covers from the SD card once more (about 650 KB each)
    constexpr size_t COVER_CACHE_SIZE = 48;
    std::deque<std::pair<std::string, std::shared_ptr<const GameDb::Cover>>> coverCache;
    std::string coverRequest;           // the TV waits for this one
    std::deque<std::string> prefetch;   // then these
    std::set<std::string> coverMissing; // no cover: not on GameTDB, or could not be loaded this run
    //! covers GameTDB does not have (every address answered 404), kept on the SD card so they
    //! are not asked for again at every start; looked for again after RECHECK_SECONDS
    //! one line per cover GameTDB doesn't have: "<id> <when> <name>"
    constexpr const char *MISSING_COVERS_FILE = LAUNCHIINE_CACHE "/missing-covers.txt";
    constexpr const char *OLD_MISSING_FILE    = LAUNCHIINE_CACHE "/covers/missing.txt";
    std::map<std::string, int64_t> coverNotOnServer; // id -> when it was found missing
    std::map<std::string, std::string> customCovers; // key -> your own image file
    bool wiiIncomplete = false;                      // the Wii / GameCube download failed
    std::atomic<uint32_t> changeCounter{0};
    std::atomic<bool> stopRequested{false};
    std::future<void> worker;
    bool networkFailed = false;

    std::string coverFile(const std::string &id) {
        bool box         = id.rfind("3d:", 0) == 0;
        std::string name = box ? id.substr(3) : id;
        //! "custom:<title id>": no ':' in a file name on the SD card (writing one hung the
        //! SD card access of the whole menu)
        std::replace(name.begin(), name.end(), ':', '_');
        return std::string(box ? COVER3D_DIR : COVER_DIR) + "/" + name + ".lcv";
    }

    uint16_t rgb565(int c) {
        return (uint16_t) (((gdTrueColorGetRed(c) >> 3) << 11) | ((gdTrueColorGetGreen(c) >> 2) << 5) | (gdTrueColorGetBlue(c) >> 3));
    }

    //! a full cover (back | spine | front, like GameTDB's coverfullHQ, 1632 x 1080) -> a box:
    //! BOX_SPINE_W px of spine, then the front COVER_MAX_W wide
    std::shared_ptr<GameDb::Cover> boxFromFull(const std::string &jpeg) {
        gdImagePtr src = gdImageCreateFromJpegPtr((int) jpeg.size(), (void *) jpeg.data());
        if (src == nullptr) {
            return nullptr;
        }
        int w = gdImageSX(src), h = gdImageSY(src);
        if (h <= 0 || w * 10 < h * 13) { // not a full cover (wider than 1.3 : 1)
            gdImageDestroy(src);
            return nullptr;
        }
        int frontW = w * 768 / 1632, spineW = w * 96 / 1632;
        int outH       = h * 480 / frontW;
        int outW       = BOX_SPINE_W + 480;
        gdImagePtr img = gdImageCreateTrueColor(outW, outH);
        if (img == nullptr) {
            gdImageDestroy(src);
            return nullptr;
        }
        gdImageCopyResampled(img, src, 0, 0, w - frontW - spineW, 0, BOX_SPINE_W, outH, spineW, h);
        gdImageCopyResampled(img, src, BOX_SPINE_W, 0, w - frontW, 0, 480, outH, frontW, h);
        gdImageDestroy(src);
        auto cover    = std::make_shared<GameDb::Cover>();
        cover->width  = outW;
        cover->height = outH;
        cover->spine  = BOX_SPINE_W;
        cover->pixels.resize((size_t) outW * outH);
        uint16_t *px = cover->pixels.data();
        for (int y = 0; y < outH; y++) {
            for (int x = 0; x < outW; x++) {
                *px++ = rgb565(gdImageTrueColorPixel(img, x, y));
            }
        }
        gdImageDestroy(img);
        return cover;
    }

    //! a front -> a box with a plain spine in the color of the front's left edge, a little darker
    std::shared_ptr<GameDb::Cover> boxFromFront(const GameDb::Cover &front) {
        if (front.width == 0 || front.height == 0 || front.spine != 0) {
            return nullptr;
        }
        int spine  = std::max(8, front.width * BOX_SPINE_W / 480);
        uint32_t r = 0, g = 0, b = 0, n = 0;
        for (int y = 0; y < front.height; y += 4) {
            for (int x = 0; x < std::min<int>(4, front.width); x++) {
                uint16_t c = front.pixels[(size_t) y * front.width + x];
                r += (c >> 11) & 0x1F;
                g += (c >> 5) & 0x3F;
                b += c & 0x1F;
                n++;
            }
        }
        n             = std::max<uint32_t>(n, 1);
        uint16_t edge = (uint16_t) (((r * 4 / 5 / n) << 11) | ((g * 4 / 5 / n) << 5) | (b * 4 / 5 / n));
        auto cover    = std::make_shared<GameDb::Cover>();
        cover->width  = front.width + spine;
        cover->height = front.height;
        cover->spine  = spine;
        cover->pixels.resize((size_t) cover->width * cover->height);
        for (int y = 0; y < front.height; y++) {
            uint16_t *row = cover->pixels.data() + (size_t) y * cover->width;
            std::fill(row, row + spine, edge);
            memcpy(row + spine, front.pixels.data() + (size_t) y * front.width, front.width * 2);
        }
        return cover;
    }

    //! JPEG -> RGB565 at most COVER_MAX_W wide. File: "LCV1", width, height (u16), pixels.
    constexpr int COVER_MAX_W = 480;
    //! frontOnly: a full box (back, spine, front side by side) is cut to its front, the right
    //! part (GameCube case: 136 mm front, 14 mm spine)
    //! boxShape: your own covers are cut (centered) to the shape of a Wii U case, 135 x 190 mm,
    //! so they fill the same space as the GameTDB covers whatever their shape
    std::shared_ptr<GameDb::Cover> jpegToCover(const std::string &jpeg, bool frontOnly = false, bool boxShape = false) {
        bool png       = jpeg.size() > 4 && (uint8_t) jpeg[0] == 0x89 && jpeg[1] == 'P';
        gdImagePtr src = png ? gdImageCreateFromPngPtr((int) jpeg.size(), (void *) jpeg.data()) : gdImageCreateFromJpegPtr((int) jpeg.size(), (void *) jpeg.data());
        if (src == nullptr) {
            return nullptr;
        }
        int w = gdImageSX(src), h = gdImageSY(src);
        if (frontOnly && w > h) {
            int frontW      = (int) (w * 136 / 286);
            gdImagePtr part = gdImageCreateTrueColor(frontW, h);
            if (part == nullptr) {
                gdImageDestroy(src);
                return nullptr;
            }
            gdImageCopy(part, src, 0, 0, w - frontW, 0, frontW, h);
            gdImageDestroy(src);
            src = part;
            w   = frontW;
        }
        if (boxShape) {
            constexpr float BOX = 135.0f / 190.0f;
            int cw = w, ch = h;
            if ((float) w / h > BOX) {
                cw = (int) (h * BOX);
            } else {
                ch = (int) (w / BOX);
            }
            if (cw != w || ch != h) {
                gdImagePtr part = gdImageCreateTrueColor(cw, ch);
                if (part == nullptr) {
                    gdImageDestroy(src);
                    return nullptr;
                }
                gdImageCopy(part, src, 0, 0, (w - cw) / 2, (h - ch) / 2, cw, ch);
                gdImageDestroy(src);
                src = part;
                w   = cw;
                h   = ch;
            }
        }
        gdImagePtr img = src;
        if (w > COVER_MAX_W) {
            int nh = (int) ((int64_t) h * COVER_MAX_W / w);
            img    = gdImageCreateTrueColor(COVER_MAX_W, nh);
            if (img == nullptr) {
                gdImageDestroy(src);
                return nullptr;
            }
            gdImageCopyResampled(img, src, 0, 0, 0, 0, COVER_MAX_W, nh, w, h);
            gdImageDestroy(src);
            w = COVER_MAX_W;
            h = nh;
        }
        auto cover    = std::make_shared<GameDb::Cover>();
        cover->width  = w;
        cover->height = h;
        cover->pixels.resize((size_t) w * h);
        uint16_t *px = cover->pixels.data();
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                int c = gdImageTrueColorPixel(img, x, y);
                *px++ = (uint16_t) (((gdTrueColorGetRed(c) >> 3) << 11) | ((gdTrueColorGetGreen(c) >> 2) << 5) | (gdTrueColorGetBlue(c) >> 3));
            }
        }
        gdImageDestroy(img);
        return cover;
    }

    //! "LCV1", width, height (u16), pixels; a box: "LCV2", width, height, spine, pixels
    void saveCover(const std::string &path, const GameDb::Cover &cover) {
        size_t head = cover.spine != 0 ? 10 : 8;
        std::vector<uint8_t> data(head + cover.pixels.size() * 2);
        memcpy(&data[0], cover.spine != 0 ? "LCV2" : "LCV1", 4);
        data[4] = cover.width >> 8;
        data[5] = cover.width & 0xFF;
        data[6] = cover.height >> 8;
        data[7] = cover.height & 0xFF;
        if (cover.spine != 0) {
            data[8] = cover.spine >> 8;
            data[9] = cover.spine & 0xFF;
        }
        memcpy(&data[head], cover.pixels.data(), cover.pixels.size() * 2); // big endian, like the GPU wants
        FSUtils::CreateSubfolder(path.substr(0, path.rfind('/')).c_str());
        FSUtils::saveBufferToFile(path.c_str(), data.data(), data.size());
    }

    std::shared_ptr<GameDb::Cover> loadCover(const std::string &path) {
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(path.c_str(), &buffer, &size) <= 0 || buffer == nullptr) {
            return nullptr;
        }
        std::shared_ptr<GameDb::Cover> cover;
        bool box = size > 10 && memcmp(buffer, "LCV2", 4) == 0;
        if (box || (size > 8 && memcmp(buffer, "LCV1", 4) == 0)) {
            uint16_t w = (buffer[4] << 8) | buffer[5], h = (buffer[6] << 8) | buffer[7];
            uint32_t head  = box ? 10 : 8;
            uint16_t spine = box ? (uint16_t) ((buffer[8] << 8) | buffer[9]) : 0;
            if (w > 0 && h > 0 && spine < w && size >= head + (uint32_t) w * h * 2) {
                cover         = std::make_shared<GameDb::Cover>();
                cover->width  = w;
                cover->height = h;
                cover->spine  = spine;
                cover->pixels.resize((size_t) w * h);
                memcpy(cover->pixels.data(), buffer + head, (size_t) w * h * 2);
            }
        }
        free(buffer);
        return cover;
    }

    //! GameTDB language code of the console language
    const char *languageCode() {
        static const char *codes[12] = {"JA", "EN", "FR", "DE", "IT", "ES", "ZHCN", "KO", "NL", "PT", "RU", "ZHTW"};
        uint32_t language            = 1;
        int32_t handle               = UCOpen();
        if (handle >= 0) {
            alignas(0x40) uint32_t value = 1;
            alignas(0x40) UCSysConfig config;
            memset(&config, 0, sizeof(config));
            strncpy(config.name, "cafe.language", sizeof(config.name) - 1);
            config.dataType = UC_DATATYPE_UNSIGNED_INT;
            config.dataSize = sizeof(value);
            config.data     = &value;
            if (UCReadSysConfig(handle, 1, &config) == 0 && value < 12) {
                language = value;
            }
            UCClose(handle);
        }
        return codes[language];
    }

    // ---- cache file: "ID\ttitle\tsynopsis\tdeveloper\tpublisher\tyear\tgenre\tplayers\n" ----

    std::string clean(const std::string &in) {
        std::string out = in;
        for (auto &c : out) {
            if (c == '\t' || c == '\r') {
                c = ' ';
            } else if (c == '\n') {
                c = '\x1F'; // keep line breaks of the synopsis
            }
        }
        return out;
    }

    std::vector<std::string> splitTabs(const std::string &line) {
        std::vector<std::string> fields;
        size_t start = 0;
        while (true) {
            size_t tab = line.find('\t', start);
            fields.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
            if (tab == std::string::npos) {
                break;
            }
            start = tab + 1;
        }
        return fields;
    }

    int64_t loadCache(std::map<std::string, GameDb::Info> &out) {
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(CACHE_FILE, &buffer, &size) <= 0 || buffer == nullptr) {
            return 0;
        }
        std::string text((const char *) buffer, size);
        free(buffer);
        int64_t checkedAt = 0;
        size_t pos        = 0;
        while (pos < text.size()) {
            size_t end = text.find('\n', pos);
            if (end == std::string::npos) {
                end = text.size();
            }
            std::string line = text.substr(pos, end - pos);
            pos              = end + 1;
            //! "checked2": since download versions of disc games are found too; an older
            //! cache ("checked") asks GameTDB again once for the games it misses
            //! "checked3": names with notes like "(DL)" are found too; older: asked again once
            if (line.rfind("checked3 ", 0) == 0) {
                checkedAt = strtoll(line.c_str() + 9, nullptr, 10);
                continue;
            }
            if (line.rfind("checked", 0) == 0) {
                continue;
            }
            auto f = splitTabs(line);
            if (f.size() < 8 || f[0].empty()) {
                continue;
            }
            for (auto &c : f[2]) {
                if (c == '\x1F') {
                    c = '\n';
                }
            }
            out[f[0]] = {f[1], f[2], f[3], f[4], f[5], f[6], f[7], f.size() > 8 && !f[8].empty() ? f[8] : f[0]};
        }
        return checkedAt;
    }

    void saveCache(const std::map<std::string, GameDb::Info> &data, int64_t checkedAt) {
        std::string text = "checked3 " + std::to_string((long long) checkedAt) + "\n";
        for (auto const &x : data) {
            const auto &i = x.second;
            text += x.first + "\t" + clean(i.title) + "\t" + clean(i.synopsis) + "\t" + clean(i.developer) + "\t" + clean(i.publisher) + "\t" +
                    clean(i.year) + "\t" + clean(i.genre) + "\t" + clean(i.players) + "\t" + i.tdbId + "\n";
        }
        FSUtils::CreateSubfolder(DIR_PATH);
        if (FSUtils::saveBufferToFile(CACHE_FILE, (void *) text.data(), text.size()) != (int32_t) text.size()) {
            DEBUG_FUNCTION_LINE("Failed to write %s", CACHE_FILE);
        }
    }

    // ---- network ----

    size_t onData(char *data, size_t size, size_t count, void *user) {
        auto *out = (std::string *) user;
        if (out->size() > 32 * 1024 * 1024) {
            return 0;
        }
        out->append(data, size * count);
        return size * count;
    }

    int onProgress(void *, double, double, double, double) {
        return stopRequested ? 1 : 0;
    }

    bool networkUp() {
        static bool connected = false;
        if (connected) {
            return true;
        }
        if (networkFailed) {
            return false;
        }
        ACInitialize();
        NNResult res = ACConnect();
        if (NNResult_IsFailure(res)) {
            DEBUG_FUNCTION_LINE("ACConnect failed: %08X", res.value);
            networkFailed = true;
            return false;
        }
        static bool curlReady = false;
        if (!curlReady) {
            curl_global_init(CURL_GLOBAL_DEFAULT);
            curlReady = true;
        }
        connected = true;
        return true;
    }

    //! status: the HTTP status (0 when there was no answer, e.g. no network or a timeout)
    bool download(const std::string &url, std::string &out, long *status = nullptr) {
        if (status != nullptr) {
            *status = 0;
        }
        if (!networkUp()) {
            return false;
        }
        CURL *curl = curl_easy_init();
        if (curl == nullptr) {
            return false;
        }
        out.clear();
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, onData);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_PROGRESSFUNCTION, onProgress);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
        //! the Wii / GameCube database is ~3.3 MB: no fixed limit for the whole transfer (it
        //! cut it off at 120 s), only for a stalled one
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 900L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 512L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "launchiine (Wii U)");
        CURLcode res  = curl_easy_perform(curl);
        long httpCode = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
        curl_easy_cleanup(curl);
        DEBUG_FUNCTION_LINE("GET %s -> curl %d, HTTP %ld, %d bytes", url.c_str(), (int) res, httpCode, (int) out.size());
        if (status != nullptr) {
            *status = res == CURLE_OK ? httpCode : 0;
        }
        return res == CURLE_OK && httpCode == 200 && !out.empty();
    }

    // ---- zip: the first file of the archive, stored or deflated ----

    bool unzipFirst(const std::string &zip, std::string &out) {
        auto u16 = [&](size_t p) { return (uint32_t) (uint8_t) zip[p] | ((uint32_t) (uint8_t) zip[p + 1] << 8); };
        auto u32 = [&](size_t p) { return u16(p) | (u16(p + 2) << 16); };
        if (zip.size() < 30 || u32(0) != 0x04034b50) {
            return false;
        }
        uint32_t method = u16(8);
        uint32_t flags  = u16(6);
        uint32_t csize  = u32(18);
        uint32_t usize  = u32(22);
        size_t data     = 30 + u16(26) + u16(28);
        if (flags & 0x08) {
            //! sizes are in the central directory
            size_t eocd = zip.rfind(std::string("PK\x05\x06", 4));
            if (eocd == std::string::npos) {
                return false;
            }
            size_t cd = u32(eocd + 16);
            if (cd + 46 > zip.size() || u32(cd) != 0x02014b50) {
                return false;
            }
            csize = u32(cd + 20);
            usize = u32(cd + 24);
        }
        if (data + csize > zip.size()) {
            return false;
        }
        if (method == 0) {
            out = zip.substr(data, csize);
            return true;
        }
        if (method != 8) {
            return false;
        }
        out.resize(usize);
        z_stream stream{};
        if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
            return false;
        }
        stream.next_in   = (Bytef *) zip.data() + data;
        stream.avail_in  = csize;
        stream.next_out  = (Bytef *) &out[0];
        stream.avail_out = usize;
        int res          = inflate(&stream, Z_FINISH);
        inflateEnd(&stream);
        return res == Z_STREAM_END;
    }

    // ---- xml ----

    std::string decodeEntities(const std::string &in) {
        std::string out;
        out.reserve(in.size());
        for (size_t i = 0; i < in.size(); i++) {
            if (in[i] != '&') {
                out += in[i];
                continue;
            }
            size_t semi = in.find(';', i);
            if (semi == std::string::npos || semi - i > 10) {
                out += in[i];
                continue;
            }
            std::string e = in.substr(i + 1, semi - i - 1);
            if (e == "amp") {
                out += '&';
            } else if (e == "lt") {
                out += '<';
            } else if (e == "gt") {
                out += '>';
            } else if (e == "quot") {
                out += '"';
            } else if (e == "apos") {
                out += '\'';
            } else if (!e.empty() && e[0] == '#') {
                uint32_t cp = e.size() > 1 && (e[1] == 'x' || e[1] == 'X') ? strtoul(e.c_str() + 2, nullptr, 16) : strtoul(e.c_str() + 1, nullptr, 10);
                //! UTF-8
                if (cp < 0x80) {
                    out += (char) cp;
                } else if (cp < 0x800) {
                    out += (char) (0xC0 | (cp >> 6));
                    out += (char) (0x80 | (cp & 0x3F));
                } else {
                    out += (char) (0xE0 | (cp >> 12));
                    out += (char) (0x80 | ((cp >> 6) & 0x3F));
                    out += (char) (0x80 | (cp & 0x3F));
                }
            } else {
                out += in.substr(i, semi - i + 1);
            }
            i = semi;
        }
        return out;
    }

    //! text of <tag>..</tag> inside [from, to)
    std::string tagText(const std::string &xml, const char *tag, size_t from, size_t to) {
        std::string open = std::string("<") + tag + ">";
        size_t start     = xml.find(open, from);
        if (start == std::string::npos || start >= to) {
            return "";
        }
        start += open.size();
        size_t end = xml.find(std::string("</") + tag + ">", start);
        if (end == std::string::npos || end > to) {
            return "";
        }
        return decodeEntities(xml.substr(start, end - start));
    }

    //! value of attr="..." of the first <tag ...> inside [from, to)
    std::string tagAttribute(const std::string &xml, const char *tag, const char *attr, size_t from, size_t to) {
        size_t start = xml.find(std::string("<") + tag + " ", from);
        if (start == std::string::npos || start >= to) {
            return "";
        }
        size_t close    = xml.find('>', start);
        std::string key = std::string(attr) + "=\"";
        size_t a        = xml.find(key, start);
        if (a == std::string::npos || a > close) {
            return "";
        }
        a += key.size();
        size_t b = xml.find('"', a);
        return b == std::string::npos ? "" : xml.substr(a, b - a);
    }

    //! "Resident Evil™ 2" -> "residentevil2": names compared without case, symbols and spaces
    std::string normalizeName(const std::string &in) {
        std::string out;
        for (unsigned char c : in) {
            if (isalnum(c)) {
                out += (char) tolower(c);
            }
        }
        if (out.rfind("the", 0) == 0 && out.size() > 6) {
            out = out.substr(3);
        }
        return out;
    }

    //! words of a name, lower case, letters and digits only
    std::vector<std::string> nameWords(const std::string &in) {
        std::vector<std::string> words;
        std::string word;
        for (unsigned char c : in + " ") {
            if (isalnum(c)) {
                word += (char) tolower(c);
            } else if (!word.empty()) {
                if (word.size() >= 2 || isdigit((unsigned char) word[0])) {
                    words.push_back(word);
                }
                word.clear();
            }
        }
        return words;
    }

    //! Does the GameTDB title fit our name? Injects carry the product code of the Wii U title
    //! they were built from, so a match by code can be a completely different game.
    bool namesFit(const std::string &ours, const std::string &theirs) {
        auto a = nameWords(ours), b = nameWords(theirs);
        if (a.empty() || b.empty()) {
            return true; // nothing to compare
        }
        int common = 0;
        for (auto &w : a) {
            common += std::find(b.begin(), b.end(), w) != b.end();
        }
        return common * 2 >= (int) a.size();
    }

    //! when a name matches several releases: US, then Europe, then the rest
    int regionRank(const std::string &tdbId) {
        char r = tdbId.size() >= 4 ? tdbId[3] : '?';
        return r == 'E' ? 3 : r == 'P' ? 2
                      : r == 'J'       ? 1
                                       : 0;
    }

    //! "TANK! TANK! TANK! (DL)" -> "TANK! TANK! TANK! ": without the notes in brackets that
    //! installers and dumps add to names ("(DL)", "[eShop]", "(USA)")
    std::string withoutNotes(const std::string &in) {
        std::string out;
        int depth = 0;
        for (char c : in) {
            if (c == '(' || c == '[') {
                depth++;
            } else if ((c == ')' || c == ']') && depth > 0) {
                depth--;
            } else if (depth == 0) {
                out += c;
            }
        }
        return out;
    }

    //! name -> key for the games still without info
    std::map<std::string, std::string> namesToMatch(const std::map<std::string, GameDb::Info> &known) {
        std::map<std::string, std::string> names;
        for (auto &x : wantedNames) {
            std::string n = normalizeName(withoutNotes(x.second));
            if (known.count(x.first) == 0 && n.size() >= 4) {
                names.emplace(n, x.first);
            }
        }
        return names;
    }

    //! Unpacks the first file of a zip piece by piece and hands every <game>..</game> block
    //! over; the Wii database is too large to unpack into memory at once.
    bool forEachGameInZip(const std::string &zip, const std::function<void(const std::string &)> &onGame) {
        auto u16 = [&](size_t p) { return (uint32_t) (uint8_t) zip[p] | ((uint32_t) (uint8_t) zip[p + 1] << 8); };
        auto u32 = [&](size_t p) { return u16(p) | (u16(p + 2) << 16); };
        if (zip.size() < 30 || u32(0) != 0x04034b50 || u16(8) != 8) {
            return false;
        }
        size_t data = 30 + u16(26) + u16(28);
        if (data >= zip.size()) {
            return false;
        }
        z_stream stream{};
        if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
            return false;
        }
        stream.next_in  = (Bytef *) zip.data() + data;
        stream.avail_in = zip.size() - data;
        std::vector<char> chunk(256 * 1024);
        std::string pending;
        int res = Z_OK;
        while (res == Z_OK && !stopRequested) {
            stream.next_out  = (Bytef *) chunk.data();
            stream.avail_out = chunk.size();
            res              = inflate(&stream, Z_NO_FLUSH);
            if (res != Z_OK && res != Z_STREAM_END) {
                break;
            }
            pending.append(chunk.data(), chunk.size() - stream.avail_out);
            size_t pos = 0;
            while (true) {
                size_t start = pending.find("<game ", pos);
                if (start == std::string::npos) {
                    break;
                }
                size_t end = pending.find("</game>", start);
                if (end == std::string::npos) {
                    pos = start;
                    break;
                }
                onGame(pending.substr(start, end + 7 - start));
                pos = end + 7;
            }
            pending.erase(0, pos);
        }
        inflateEnd(&stream);
        return res == Z_STREAM_END;
    }

    GameDb::Info readGame(const std::string &xml, size_t pos, size_t end, const std::string &localeTag) {
        GameDb::Info info;
        size_t locale = xml.find(localeTag, pos);
        if (locale != std::string::npos && locale < end) {
            size_t localeEnd = xml.find("</locale>", locale);
            info.title       = tagText(xml, "title", locale, localeEnd);
            info.synopsis    = tagText(xml, "synopsis", locale, localeEnd);
        }
        info.developer = tagText(xml, "developer", pos, end);
        info.publisher = tagText(xml, "publisher", pos, end);
        info.year      = tagAttribute(xml, "date", "year", pos, end);
        info.genre     = tagText(xml, "genre", pos, end);
        info.players   = tagAttribute(xml, "input", "players", pos, end);
        return info;
    }

    //! words for comparing names: "Zero" = "0", roman numbers = digits, without "the"
    std::vector<std::string> matchWords(const std::string &name) {
        static const std::map<std::string, std::string> same = {{"zero", "0"}, {"one", "1"}, {"two", "2"}, {"three", "3"}, {"ii", "2"}, {"iii", "3"}, {"iv", "4"}, {"vi", "6"}, {"vii", "7"}, {"viii", "8"}};
        std::vector<std::string> words;
        for (auto &w : nameWords(name)) {
            if (w == "the" || w == "and" || w == "of" || w == "an") {
                continue;
            }
            auto it = same.find(w);
            words.push_back(it != same.end() ? it->second : w);
        }
        return words;
    }

    //! 0..1, how well two names fit; 0 when their numbers differ (Resident Evil 2 / 4)
    float nameScore(const std::vector<std::string> &a, const std::vector<std::string> &b) {
        if (a.empty() || b.empty()) {
            return 0.0f;
        }
        auto numbers = [](const std::vector<std::string> &words) {
            std::set<std::string> n;
            for (auto &w : words) {
                if (isdigit((unsigned char) w[0])) {
                    n.insert(w);
                }
            }
            return n;
        };
        if (numbers(a) != numbers(b)) {
            return 0.0f;
        }
        int common = 0;
        for (auto &w : a) {
            common += std::find(b.begin(), b.end(), w) != b.end();
        }
        float score = (float) common / (float) std::max(a.size(), b.size());
        //! every word of the inject's name in the database title ("Winning Eleven 6 Final
        //! Evolution" in "World Soccer Winning Eleven 6 Final Evolution"): good enough
        if (common == (int) a.size() && a.size() >= 3) {
            score = std::max(score, 0.8f);
        }
        return score;
    }

    //! injects: their product code is the one of the Wii U title they were built from, so
    //! they are found by name in the Wii / GameCube database (GameCube games are in it too)
    void matchWiiByName(std::map<std::string, GameDb::Info> &out) {
        constexpr float MIN_SCORE = 0.75f;
        struct Wanted {
            std::string key, name;
            std::vector<std::string> words;
            float score = 0.0f;
            int rank    = -1;
            std::string title;
            GameDb::Info info;
        };
        std::vector<Wanted> wanted;
        for (auto &x : wantedNames) {
            if (out.count(x.first) != 0) {
                continue;
            }
            Wanted w;
            w.key   = x.first;
            w.name  = x.second;
            w.words = matchWords(x.second);
            if (!w.words.empty()) {
                DEBUG_FUNCTION_LINE("Looking for \"%s\" in the Wii/GameCube database", x.second.c_str());
                wanted.push_back(std::move(w));
            }
        }
        if (wanted.empty() || stopRequested) {
            return;
        }
        std::string zip;
        if (!download(WII_DB_URL, zip)) {
            wiiIncomplete = true;
            return;
        }
        int games = 0;
        bool ok   = forEachGameInZip(zip, [&](const std::string &game) {
            games++;
            size_t end       = game.size();
            size_t en        = game.find("<locale lang=\"EN\">");
            std::string name = en == std::string::npos ? "" : tagText(game, "title", en, game.find("</locale>", en));
            if (name.empty()) {
                //! games released only in Japan have no English title: the game's main name
                size_t a = game.find("name=\"");
                if (a != std::string::npos) {
                    size_t b = game.find('"', a + 6);
                    if (b != std::string::npos) {
                        name = game.substr(a + 6, b - a - 6);
                    }
                }
            }
            if (name.empty()) {
                return;
            }
            auto words = matchWords(name);
            std::string tdbId;
            for (auto &w : wanted) {
                float score = nameScore(w.words, words);
                if (score < MIN_SCORE || score < w.score) {
                    continue;
                }
                if (tdbId.empty()) {
                    tdbId = tagText(game, "id", 0, end);
                }
                int rank = regionRank(tdbId);
                if (score == w.score && rank <= w.rank) {
                    continue;
                }
                w.score = score;
                w.rank  = rank;
                w.title = name;
                w.info  = readGame(game, 0, end, "<locale lang=\"EN\">");
                if (w.info.title.empty()) {
                    w.info.title = name;
                }
                w.info.tdbId = "wii/" + tdbId;
            }
          });
        int found = 0;
        for (auto &w : wanted) {
            if (w.score > 0.0f) {
                found++;
                out[w.key] = w.info;
                DEBUG_FUNCTION_LINE("\"%s\" -> %s \"%s\" (%d%%)", w.name.c_str(), w.info.tdbId.c_str(), w.title.c_str(), (int) (w.score * 100));
            } else {
                DEBUG_FUNCTION_LINE("\"%s\": not in the Wii/GameCube database", w.name.c_str());
            }
        }
        DEBUG_FUNCTION_LINE("GameTDB Wii/GameCube: %d of %d found by name in %d games%s", found, (int) wanted.size(), games, ok ? "" : " (database incomplete)");
        if (!ok) {
            wiiIncomplete = true;
        }
    }

    //! Reads the games we want from one database download. The locale is the language of the
    //! download (with LANG=PT the English synopsis is left out, so English is a second pass).
    void parseDatabase(const std::string &xml, const std::set<std::string> &ids, const char *lang, std::map<std::string, GameDb::Info> &out,
                       const std::map<std::string, std::string> &names = {}) {
        //! eShop games are listed with 4 characters only ("BMTE" for our "BMTETL")
        std::map<std::string, std::string> shortIds;
        for (auto &id : ids) {
            shortIds.emplace(id.substr(0, 4), id);
        }
        size_t pos = 0;
        int found  = 0;
        std::set<std::string> rejected;
        std::set<std::string> exactIds; // found by their own id: a loose match never replaces them
        std::string localeWanted = std::string("<locale lang=\"") + lang + "\">";
        while ((pos = xml.find("<game ", pos)) != std::string::npos) {
            size_t end = xml.find("</game>", pos);
            if (end == std::string::npos) {
                break;
            }
            std::string tdbId = tagText(xml, "id", pos, end);
            std::string ours;
            bool taken = false;
            if (ids.count(tdbId) != 0) {
                ours = tdbId;
            } else if (tdbId.size() == 4 && shortIds.count(tdbId) != 0) {
                ours = shortIds[tdbId];
            } else if (tdbId.size() == 6 && shortIds.count(tdbId.substr(0, 4)) != 0) {
                //! the same game code with another company code: the download version of a
                //! disc game ("ATKEAF" on GameTDB for a "WUP-N-ATKE" from the eShop). Only when
                //! nothing fits better, and the name must fit too (see below)
                ours  = shortIds[tdbId.substr(0, 4)];
                taken = exactIds.count(ours) != 0 || out.count(ours) != 0;
                if (taken) {
                    ours.clear();
                }
            }
            if (!ours.empty() && !names.empty()) {
                //! English pass: the code must also fit the name, or it is an inject
                size_t en         = xml.find("<locale lang=\"EN\">", pos);
                std::string title = en != std::string::npos && en < end ? tagText(xml, "title", en, xml.find("</locale>", en)) : "";
                auto ourName      = wantedNames.find(ours);
                if (ourName != wantedNames.end() && !namesFit(ourName->second, title)) {
                    DEBUG_FUNCTION_LINE("%s: \"%s\" is not \"%s\", looking it up by name", ours.c_str(), ourName->second.c_str(), title.c_str());
                    rejected.insert(ours);
                    ours.clear();
                }
            }
            if (ours.empty() && !names.empty()) {
                //! not found by its code (e.g. an inject): by its English name
                size_t en = xml.find("<locale lang=\"EN\">", pos);
                if (en != std::string::npos && en < end) {
                    auto match = names.find(normalizeName(tagText(xml, "title", en, xml.find("</locale>", en))));
                    if (match != names.end() && out.count(match->second) == 0) {
                        ours = match->second;
                    }
                }
            }
            if (!ours.empty()) {
                GameDb::Info info;
                info.tdbId    = tdbId;
                size_t locale = xml.find(localeWanted, pos);
                if (locale != std::string::npos && locale < end) {
                    size_t localeEnd = xml.find("</locale>", locale);
                    info.title       = tagText(xml, "title", locale, localeEnd);
                    info.synopsis    = tagText(xml, "synopsis", locale, localeEnd);
                }
                info.developer = tagText(xml, "developer", pos, end);
                info.publisher = tagText(xml, "publisher", pos, end);
                info.year      = tagAttribute(xml, "date", "year", pos, end);
                info.genre     = tagText(xml, "genre", pos, end);
                info.players   = tagAttribute(xml, "input", "players", pos, end);
                if (ours == tdbId || tdbId.size() == 4) {
                    exactIds.insert(ours);
                }
                out[ours] = info;
                found++;
            }
            pos = end + 7;
        }
        DEBUG_FUNCTION_LINE("GameTDB (%s): %d of %d games found", lang, found, (int) ids.size());
    }

    bool readDatabase(const char *lang, const std::set<std::string> &ids, std::map<std::string, GameDb::Info> &out) {
        std::string zip;
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(MANUAL_ZIP, &buffer, &size) > 0 && buffer != nullptr) {
            DEBUG_FUNCTION_LINE("Using %s", MANUAL_ZIP);
            zip.assign((const char *) buffer, size);
            free(buffer);
        } else if (!download(std::string(DB_URL) + lang, zip)) {
            return false;
        }
        std::string xml;
        if (!unzipFirst(zip, xml)) {
            DEBUG_FUNCTION_LINE("Could not unpack the GameTDB database (%d bytes)", (int) zip.size());
            return false;
        }
        zip.clear();
        zip.shrink_to_fit();
        //! by name only in the English pass (the names of the titles are compared with it)
        std::map<std::string, std::string> names;
        if (strcmp(lang, "EN") == 0) {
            std::map<std::string, GameDb::Info> none;
            names = namesToMatch(none); // a match by id later in the file still wins
        }
        parseDatabase(xml, ids, lang, out, names);
        return true;
    }

    //! console language first, every empty field filled from English
    bool loadDatabase(const std::set<std::string> &ids, std::map<std::string, GameDb::Info> &out) {
        std::string lang = languageCode();
        std::map<std::string, GameDb::Info> english;
        if (!readDatabase("EN", ids, english)) {
            return false;
        }
        if (lang == "EN" || stopRequested) {
            out.swap(english);
            matchWiiByName(out);
            return true;
        }
        std::map<std::string, GameDb::Info> local;
        readDatabase(lang.c_str(), ids, local); // without it English is still fine
        out.swap(english);
        matchWiiByName(out);
        for (auto &x : local) {
            if (out.count(x.first) == 0) {
                continue; // e.g. an inject: its code points at another game
            }
            GameDb::Info &target  = out[x.first];
            const GameDb::Info &l = x.second;
            for (auto field : {&GameDb::Info::title, &GameDb::Info::synopsis, &GameDb::Info::developer, &GameDb::Info::publisher,
                               &GameDb::Info::year, &GameDb::Info::genre, &GameDb::Info::players, &GameDb::Info::tdbId}) {
                if (!(l.*field).empty()) {
                    target.*field = l.*field;
                }
            }
        }
        return true;
    }

    //! front cover, by region of the id (4th letter), larger first
    void loadMissingCovers(int64_t now) {
        remove(OLD_MISSING_FILE); // where it was before v0.6: asked again once
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(MISSING_COVERS_FILE, &buffer, &size) < 0 || buffer == nullptr) {
            return;
        }
        std::string text((const char *) buffer, size);
        free(buffer);
        //! "v2": written since the other ids of a game are tried too; an older list is
        //! forgotten, so the games in it are asked for again right away
        if (text.compare(0, 3, "v2\n") != 0) {
            DEBUG_FUNCTION_LINE("Covers not on GameTDB: old list, asking again");
            return;
        }
        size_t pos = 3, kept = 0;
        while (pos < text.size()) {
            size_t end = text.find('\n', pos);
            if (end == std::string::npos) {
                end = text.size();
            }
            std::string line = text.substr(pos, end - pos);
            pos              = end + 1;
            size_t space     = line.find(' ');
            if (space == std::string::npos || space == 0) {
                continue;
            }
            std::string id = line.substr(0, space);
            int64_t since  = strtoll(line.c_str() + space + 1, nullptr, 10);
            //! a week later (or with a clock that went back) GameTDB is asked again; your own
            //! cover wins over the entry
            std::string key = id.rfind("3d:", 0) == 0 ? id.substr(3) : id;
            if (newlyFound.count(key) != 0) {
                continue; // found on GameTDB just now (by name, by game code): try its cover
            }
            if (since > 0 && since <= now && now - since < RECHECK_SECONDS && id.rfind("3d:", 0) == 0) {
                coverNotOnServer[id] = since; // no full cover: the box is made from the front
                fullMissing.insert(id);
            } else if (since > 0 && since <= now && now - since < RECHECK_SECONDS && customCovers.count(id) == 0) {
                coverNotOnServer[id] = since;
                coverMissing.insert(id);
                kept++;
            }
        }
        DEBUG_FUNCTION_LINE("Covers not on GameTDB: %u (asked again after a week)", (uint32_t) kept);
    }

    void saveMissingCovers() {
        std::string text = "v2\n";
        char line[64];
        for (auto &entry : coverNotOnServer) {
            //! the name like the menu shows it, to find the game in the list (read back: only
            //! the id and the time, the name is after them)
            std::string key = entry.first.rfind("3d:", 0) == 0 ? entry.first.substr(3) : entry.first;
            auto name       = wantedNames.find(key);
            snprintf(line, sizeof(line), " %lld", (long long) entry.second);
            text += entry.first + line;
            if (name != wantedNames.end() && !name->second.empty()) {
                std::string clean = name->second;
                std::replace(clean.begin(), clean.end(), '\n', ' ');
                text += " " + clean;
            }
            text += "\n";
        }
        FSUtils::CreateSubfolder(LAUNCHIINE_CACHE);
        FSUtils::saveBufferToFile(MISSING_COVERS_FILE, (void *) text.data(), text.size());
    }

    //! one GameTDB id: every kind of cover in the given region folders. Fills status/all404.
    std::shared_ptr<GameDb::Cover> downloadCoverOf(const std::string &id, bool wii, const std::vector<const char *> &kinds,
                                                   const std::vector<std::string> &regions, const std::string &savePath, bool &all404) {
        for (const char *kind : kinds) {
            for (auto &r : regions) {
                if (stopRequested) {
                    return nullptr;
                }
                std::string data;
                long status = 0;
                if (download(std::string(wii ? WII_COVER_URL : COVER_URL) + kind + "/" + r + "/" + id + (wii ? ".png" : ".jpg"), data, &status)) {
                    auto cover = jpegToCover(data, strcmp(kind, "coverfullHQ") == 0);
                    if (cover == nullptr) {
                        DEBUG_FUNCTION_LINE("Could not decode the cover of %s", id.c_str());
                        all404 = false;
                        return nullptr;
                    }
                    saveCover(savePath, *cover);
                    return cover;
                }
                if (networkFailed) {
                    all404 = false;
                    return nullptr;
                }
                all404 &= status == 404;
            }
        }
        return nullptr;
    }

    std::vector<std::string> regionFolders(char region) {
        if (region == 'J') {
            return {"JA", "US"};
        }
        if (region == 'P') {
            return {"EN", "PT", "FR", "DE", "ES", "IT", "US"};
        }
        return {"US", "EN"};
    }

    //! notOnServer: true when every address answered 404, so the cover does not exist (not a
    //! network problem, a timeout or a broken image, which are tried again at the next start).
    //! otherIds: the same game under other GameTDB ids (eShop "AVEE" vs. our "AVEE01" from the
    //! product code, the disc release), tried when the first one has no cover.
    std::shared_ptr<GameDb::Cover> downloadCover(const std::string &fullId, const std::string &savePath, bool &notOnServer,
                                                 const std::vector<std::string> &otherIds = {}) {
        notOnServer = false;
        bool all404 = true;
        //! "wii/G2RE08": a Wii / GameCube cover (PNG), otherwise a Wii U one (JPEG)
        bool wii       = fullId.rfind("wii/", 0) == 0;
        std::string id = wii ? fullId.substr(4) : fullId;
        char region    = id.size() >= 4 ? id[3] : 'E';
        //! GameCube games only have small fronts: try the full box in high quality before
        bool gameCube                   = wii && !id.empty() && (id[0] == 'G' || id[0] == 'D');
        std::vector<const char *> kinds = {"coverHQ", "coverM"};
        if (gameCube) {
            kinds.push_back("coverfullHQ");
        }
        kinds.push_back("cover");
        auto cover = downloadCoverOf(id, wii, kinds, regionFolders(region), savePath, all404);
        if (cover != nullptr || !all404 || wii) {
            notOnServer = cover == nullptr && all404 && !stopRequested;
            return cover;
        }
        //! Wii U games: the same game under other ids, then in the other regions ("AVEE" has
        //! no cover on GameTDB, "AVEP" has). Only the big covers, in the region's own folder.
        std::vector<std::string> tried = {id};
        std::vector<std::string> more  = otherIds;
        if (id.size() >= 4) {
            std::string code = id.substr(0, 3);
            for (char r : std::string("EPJ")) {
                if (r != region) {
                    more.push_back(code + r);
                }
            }
        }
        for (auto &other : more) {
            if (other.size() < 4 || std::find(tried.begin(), tried.end(), other) != tried.end()) {
                continue;
            }
            tried.push_back(other);
            char r                        = other[3];
            std::vector<std::string> fold = {r == 'J' ? "JA" : (r == 'P' ? "EN" : "US")};
            cover                         = downloadCoverOf(other, false, {"coverHQ", "coverM"}, fold, savePath, all404);
            if (cover != nullptr) {
                DEBUG_FUNCTION_LINE("No cover for %s on GameTDB, using the one of %s", id.c_str(), other.c_str());
                return cover;
            }
            if (!all404) {
                return nullptr;
            }
        }
        notOnServer = all404 && !stopRequested;
        return nullptr;
    }

    //! the GameTDB id of a key (eShop games: 4 characters) and the other ids worth a try
    std::string tdbIdOf(const std::string &id, std::vector<std::string> &otherIds) {
        std::string tdbId = id;
        {
            std::lock_guard<std::mutex> guard(lock);
            auto info = infos.find(id);
            if (info != infos.end() && !info->second.tdbId.empty()) {
                tdbId = info->second.tdbId;
            }
        }
        //! our id from the product code ("AVEE01") when GameTDB knows the game as "AVEE"
        if (tdbId != id && id.size() == 6) {
            otherIds.push_back(id);
        }
        return tdbId;
    }

    //! the flat cover (front) of a key: your own, from the SD card or from GameTDB
    std::shared_ptr<GameDb::Cover> loadFront(const std::string &id, bool &notOnServer, OSTime loadStart) {
        std::shared_ptr<GameDb::Cover> cover;
        std::string customPath;
        {
            std::lock_guard<std::mutex> guard(lock);
            auto custom = customCovers.find(id);
            if (custom != customCovers.end()) {
                customPath = custom->second;
            }
        }
        if (!customPath.empty()) {
            uint8_t *data = nullptr;
            uint32_t size = 0;
            if (FSUtils::LoadFileToMem(customPath.c_str(), &data, &size) >= 0 && data != nullptr) {
                cover = jpegToCover(std::string((const char *) data, size), false, true);
                free(data);
            }
            DEBUG_FUNCTION_LINE("Your cover for %s (%s): %s in %lld ms", id.c_str(), customPath.c_str(), cover != nullptr ? "ok" : "could not be read",
                                OSTicksToMilliseconds(OSGetTime() - loadStart));
        }
        if (cover == nullptr) {
            cover = loadCover(coverFile(id));
            if (cover != nullptr) {
                DEBUG_FUNCTION_LINE("Cover %s from the SD card in %lld ms", id.c_str(), OSTicksToMilliseconds(OSGetTime() - loadStart));
            }
        }
        //! "custom:<title id>": homebrew / system apps, only your own cover, never GameTDB
        if (cover == nullptr && !networkFailed && id.rfind("custom:", 0) != 0) {
            bool known;
            {
                std::lock_guard<std::mutex> guard(lock);
                known = coverMissing.count(id) != 0;
            }
            bool unknown;
            {
                std::lock_guard<std::mutex> guard(lock);
                unknown = dbRefreshing && infos.count(id) == 0;
            }
            if (unknown) {
                lastDeferred = true; // its GameTDB id may come with the database
                std::lock_guard<std::mutex> guard(lock);
                deferred.insert(id);
            } else if (!known) {
                std::vector<std::string> otherIds;
                std::string tdbId = tdbIdOf(id, otherIds);
                cover             = downloadCover(tdbId, coverFile(id), notOnServer, otherIds);
            }
        }
        return cover;
    }

    //! GameTDB's full cover (back, spine, front) of the game or the same game elsewhere -> a box
    std::shared_ptr<GameDb::Cover> downloadFullBox(const std::string &id, const std::string &savePath, bool &all404) {
        std::vector<std::string> otherIds;
        std::string tdbId = tdbIdOf(id, otherIds);
        all404            = true;
        if (tdbId.rfind("wii/", 0) == 0 || tdbId.size() < 4) {
            return nullptr; // Wii / GameCube boxes are made from the front
        }
        std::vector<std::string> ids = {tdbId};
        ids.insert(ids.end(), otherIds.begin(), otherIds.end());
        for (char r : std::string("EPJ")) {
            if (r != tdbId[3]) {
                ids.push_back(tdbId.substr(0, 3) + r);
            }
        }
        std::vector<std::string> tried;
        for (auto &candidate : ids) {
            if (candidate.size() < 4 || std::find(tried.begin(), tried.end(), candidate) != tried.end()) {
                continue;
            }
            tried.push_back(candidate);
            std::vector<std::string> folders = candidate == tdbId ? regionFolders(candidate[3])
                                                                  : std::vector<std::string>{candidate[3] == 'J' ? "JA" : (candidate[3] == 'P' ? "EN" : "US")};
            for (auto &folder : folders) {
                if (stopRequested) {
                    all404 = false;
                    return nullptr;
                }
                std::string data;
                long status = 0;
                if (download(std::string(COVER_URL) + "coverfullHQ/" + folder + "/" + candidate + ".jpg", data, &status)) {
                    auto box = boxFromFull(data);
                    if (box == nullptr) {
                        DEBUG_FUNCTION_LINE("Could not decode the full cover of %s", candidate.c_str());
                        all404 = false;
                        return nullptr;
                    }
                    saveCover(savePath, *box);
                    DEBUG_FUNCTION_LINE("3D cover of %s from the full cover of %s", id.c_str(), candidate.c_str());
                    return box;
                }
                if (networkFailed) {
                    all404 = false;
                    return nullptr;
                }
                all404 &= status == 404;
            }
        }
        return nullptr;
    }

    //! "3d:<key>": the box of a key. Your own cover first (with a plain spine), then the box
    //! on the SD card, GameTDB's full cover, and the front with a plain spine.
    std::shared_ptr<GameDb::Cover> loadBox(const std::string &id, OSTime loadStart) {
        std::string base = id.substr(3);
        bool custom;
        {
            std::lock_guard<std::mutex> guard(lock);
            custom = customCovers.count(base) != 0;
        }
        std::shared_ptr<GameDb::Cover> box;
        if (custom) {
            //! your own cover as a box, kept on the SD card while the picture is not newer
            //! (a PNG takes ~0.5 s to read)
            std::string picture;
            {
                std::lock_guard<std::mutex> guard(lock);
                picture = customCovers[base];
            }
            struct stat src {
            }, dst{};
            if (stat(picture.c_str(), &src) == 0 && stat(coverFile(id).c_str(), &dst) == 0 && dst.st_mtime >= src.st_mtime) {
                box = loadCover(coverFile(id));
            }
            if (box == nullptr) {
                bool unused = false;
                auto front  = loadFront(base, unused, loadStart);
                if (front != nullptr && (box = boxFromFront(*front)) != nullptr) {
                    saveCover(coverFile(id), *box);
                }
            }
            return box;
        }
        {
            box = loadCover(coverFile(id));
            bool noFull;
            {
                std::lock_guard<std::mutex> guard(lock);
                noFull = fullMissing.count(id) != 0;
            }
            if (box == nullptr && !noFull && !networkFailed && base.rfind("custom:", 0) != 0) {
                //! the box from the front now, the full cover later (each miss costs ~2.5 s
                //! of requests, the covers on the screen must not wait for them)
                std::lock_guard<std::mutex> guard(lock);
                if (std::find(fullUpgrades.begin(), fullUpgrades.end(), id) == fullUpgrades.end()) {
                    fullUpgrades.push_back(id);
                }
            }
        }
        if (box == nullptr) {
            std::shared_ptr<const GameDb::Cover> front;
            {
                std::lock_guard<std::mutex> guard(lock);
                for (auto &entry : coverCache) {
                    if (entry.first == base) {
                        front = entry.second;
                    }
                }
            }
            bool notOnServer = false;
            if (front == nullptr) {
                auto loaded = loadFront(base, notOnServer, loadStart);
                front       = loaded;
                std::lock_guard<std::mutex> guard(lock);
                if (loaded == nullptr && !lastDeferred) {
                    coverMissing.insert(base);
                    if (notOnServer) {
                        coverNotOnServer[base] = (int64_t) time(nullptr);
                        saveMissingCovers();
                    }
                }
                //! the front is not kept: only the box is shown (the memory goes to more boxes)
            }
            if (front != nullptr) {
                box = boxFromFront(*front);
            }
        }
        return box;
    }

    void run() {
        std::set<std::string> ids;
        {
            std::lock_guard<std::mutex> guard(lock);
            ids = wantedIds;
        }
        std::map<std::string, GameDb::Info> cached;
        int64_t checkedAt = loadCache(cached);
        {
            std::lock_guard<std::mutex> guard(lock);
            infos = cached;
        }
        changeCounter++;

        bool missing = false;
        for (auto &id : ids) {
            missing |= cached.count(id) == 0;
        }
        int64_t now = (int64_t) time(nullptr);
        {
            std::lock_guard<std::mutex> guard(lock);
            loadMissingCovers(now);
        }
        //! GameTDB's databases (up to ~4 MB, a minute or two) in their own thread: the covers
        //! on the SD card and the ones of known games come meanwhile
        std::thread dbThread;
        if (missing && (checkedAt == 0 || now - checkedAt > RECHECK_SECONDS || now < checkedAt) && !stopRequested) {
            dbRefreshing = true;
            dbThread     = std::thread([ids, cached, now]() mutable {
                std::map<std::string, GameDb::Info> fresh;
                std::set<std::string> found;
                if (loadDatabase(ids, fresh) && !stopRequested) {
                    for (auto &x : fresh) {
                        if (cached.count(x.first) == 0) {
                            found.insert(x.first);
                        }
                        cached[x.first] = x.second;
                    }
                    //! the Wii / GameCube part failed: try again at the next start
                    saveCache(cached, wiiIncomplete ? 0 : now);
                    if (wiiIncomplete) {
                        DEBUG_FUNCTION_LINE("Wii/GameCube database incomplete, trying again at the next start");
                    }
                }
                std::lock_guard<std::mutex> guard(lock);
                infos = cached;
                //! games found just now (by name, by game code): an old "no cover" doesn't count
                for (auto &key : found) {
                    for (const std::string &id : {key, "3d:" + key}) {
                        coverMissing.erase(id);
                        coverNotOnServer.erase(id);
                        fullMissing.erase(id);
                    }
                }
                if (!found.empty()) {
                    saveMissingCovers();
                }
                deferred.clear();
                dbRefreshing = false;
                changeCounter++;
                wake.notify_all();
                });
        }

        //! covers: first what the TV waits for, then the pages around the selection
        std::string upgrade;
        while (!stopRequested) {
            std::string id;
            {
                std::unique_lock<std::mutex> guard(lock);
                auto cached = [](const std::string &key) {
                    for (auto &entry : coverCache) {
                        if (entry.first == key) {
                            return true;
                        }
                    }
                    return coverMissing.count(key) != 0 || deferred.count(key) != 0;
                };
                while (!prefetch.empty() && cached(prefetch.front())) {
                    prefetch.pop_front();
                }
                wake.wait(guard, [&] {
                    return stopRequested || (!coverRequest.empty() && !cached(coverRequest)) || !prefetch.empty() || (!fullUpgrades.empty() && !networkFailed && !dbRefreshing);
                });
                if (stopRequested) {
                    break;
                }
                if (!coverRequest.empty() && !cached(coverRequest)) {
                    id = coverRequest;
                } else if (!prefetch.empty()) {
                    id = prefetch.front();
                    prefetch.pop_front();
                    if (cached(id)) {
                        continue;
                    }
                } else if (!fullUpgrades.empty() && !networkFailed && !dbRefreshing) {
                    upgrade = fullUpgrades.front();
                    fullUpgrades.pop_front();
                } else {
                    continue;
                }
            }
            if (!upgrade.empty()) {
                //! nothing else waits: GameTDB's full cover of a box made from the front
                bool all404 = false;
                auto box    = downloadFullBox(upgrade.substr(3), coverFile(upgrade), all404);
                std::lock_guard<std::mutex> guard(lock);
                if (box != nullptr) {
                    for (auto it = coverCache.begin(); it != coverCache.end();) {
                        it = it->first == upgrade ? coverCache.erase(it) : std::next(it);
                    }
                    coverCache.emplace_back(upgrade, box);
                    while (coverCache.size() > COVER_CACHE_SIZE) {
                        coverCache.pop_front();
                    }
                    upgraded.insert(upgrade);
                    changeCounter++;
                } else if (all404 && !stopRequested) {
                    fullMissing.insert(upgrade);
                    coverNotOnServer[upgrade] = (int64_t) time(nullptr);
                    saveMissingCovers();
                }
                upgrade.clear();
                continue;
            }

            OSTime loadStart = OSGetTime();
            bool notOnServer = false;
            std::shared_ptr<GameDb::Cover> cover;
            if (id.rfind("3d:", 0) == 0) {
                cover = loadBox(id, loadStart);
            } else {
                cover = loadFront(id, notOnServer, loadStart);
            }
            std::lock_guard<std::mutex> guard(lock);
            if (cover == nullptr && lastDeferred) {
                //! a game GameTDB's database (still loading) may know: asked again after it
                lastDeferred = false;
                deferred.insert(id);
                continue;
            }
            if (cover == nullptr) {
                coverMissing.insert(id);
                if (notOnServer) {
                    coverNotOnServer[id] = (int64_t) time(nullptr);
                    saveMissingCovers();
                    DEBUG_FUNCTION_LINE("No cover for %s on GameTDB, not asked again for a week", id.c_str());
                }
            } else {
                coverCache.emplace_back(id, cover);
                while (coverCache.size() > COVER_CACHE_SIZE) {
                    coverCache.pop_front();
                }
            }
            changeCounter++;
        }
        if (dbThread.joinable()) {
            dbThread.join();
        }
    }
} // namespace

std::string GameDb::idFromProductCode(const std::string &productCode) {
    //! "WUP-P-AMKE/0001": the last 4 characters of the product code and of the company code
    size_t slash = productCode.find('/');
    if (slash == std::string::npos || slash < 4 || productCode.size() < slash + 3) {
        return "";
    }
    std::string product = productCode.substr(slash - 4, 4);
    std::string company = productCode.substr(productCode.size() - 2);
    for (char c : product + company) {
        if (!isalnum((unsigned char) c)) {
            return "";
        }
    }
    return product + company;
}

void GameDb::setCustomCovers(const std::map<std::string, std::string> &covers) {
    std::lock_guard<std::mutex> guard(lock);
    customCovers = covers;
    for (auto &entry : covers) {
        coverMissing.erase(entry.first);
    }
    DEBUG_FUNCTION_LINE("Your own covers: %u", (uint32_t) covers.size());
}

void GameDb::start(const std::vector<std::pair<std::string, std::string>> &games) {
    if (worker.valid()) {
        return;
    }
    {
        std::lock_guard<std::mutex> guard(lock);
        wantedIds.clear();
        wantedNames.clear();
        for (auto &game : games) {
            if (!game.first.empty()) {
                wantedIds.insert(game.first);
                wantedNames[game.first] = game.second;
            }
        }
    }
    stopRequested = false;
    worker        = std::async(std::launch::async, run);
}

void GameDb::stop() {
    {
        std::lock_guard<std::mutex> guard(lock);
        stopRequested = true;
    }
    wake.notify_all();
    if (worker.valid()) {
        worker.wait();
    }
}

bool GameDb::get(const std::string &id, Info &out) {
    std::lock_guard<std::mutex> guard(lock);
    auto it = infos.find(id);
    if (it == infos.end()) {
        return false;
    }
    out = it->second;
    return true;
}

GameDb::CoverState GameDb::getCover(const std::string &key, std::shared_ptr<const Cover> &out) {
    if (key.empty()) {
        return CoverState::None;
    }
    std::string id = boxes ? "3d:" + key : key;
    std::lock_guard<std::mutex> guard(lock);
    for (auto it = coverCache.begin(); it != coverCache.end(); ++it) {
        if (it->first == id) {
            out = it->second;
            //! most recently used to the back
            auto entry = *it;
            coverCache.erase(it);
            coverCache.push_back(entry);
            return CoverState::Ready;
        }
    }
    if (coverMissing.count(id) != 0) {
        return CoverState::None;
    }
    if (coverRequest != id) {
        coverRequest = id;
        wake.notify_all();
    }
    return CoverState::Pending;
}

std::vector<std::string> GameDb::takeUpgradedCovers() {
    std::lock_guard<std::mutex> guard(lock);
    std::vector<std::string> keys;
    for (auto &id : upgraded) {
        keys.push_back(id.substr(3));
    }
    upgraded.clear();
    return keys;
}

void GameDb::setCovers3D(bool on) {
    boxes = on;
}

bool GameDb::covers3D() {
    return boxes;
}

void GameDb::prefetchCovers(const std::vector<std::string> &ids) {
    std::lock_guard<std::mutex> guard(lock);
    prefetch.clear();
    for (auto &id : ids) {
        prefetch.push_back(boxes && !id.empty() ? "3d:" + id : id);
    }
    wake.notify_all();
}

uint32_t GameDb::generation() {
    return changeCounter;
}
