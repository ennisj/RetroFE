/* This file is part of RetroFE.
 *
 * RetroFE is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * RetroFE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with RetroFE.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "Download.h"
#include "Hash.h"
#include "../Utility/Log.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <thread>

namespace fs = std::filesystem;

namespace
{
    const uint64_t margin = 64ull * 1024 * 1024;

    // The file name a URL or path ends in, for messages
    std::string displayName(const std::string& location)
    {
        std::string name = location.substr(0, location.find_first_of("?#"));
        size_t slash = name.find_last_of("/\\");
        return slash == std::string::npos ? name : name.substr(slash + 1);
    }

    uint64_t sizeOf(const fs::path& path)
    {
        std::error_code ec;
        uint64_t size = fs::file_size(path, ec);
        return ec ? 0 : size;
    }
}

namespace Downloads
{
    std::string describeSize(uint64_t bytes)
    {
        const char* units[] = { "bytes", "KB", "MB", "GB", "TB" };
        double value = static_cast<double>(bytes);
        int unit = 0;
        while (value >= 1024 && unit < 4) {
            value /= 1024;
            ++unit;
        }
        char text[32];
        snprintf(text, sizeof(text), unit == 0 ? "%.0f %s" : "%.1f %s", value, units[unit]);
        return text;
    }

    Resume planResume(bool exists, uint64_t partSize, uint64_t expected)
    {
        if (!exists || partSize == 0) return Resume::Fresh;
        if (expected == 0) return Resume::Continue;
        if (partSize == expected) return Resume::Complete;
        if (partSize > expected) return Resume::Discard;
        return Resume::Continue;
    }

    int backoffDelay(int attempt)
    {
        int delay = 2000;
        for (int i = 1; i < attempt && delay < 60000; ++i) {
            delay *= 2;
        }
        return std::min(delay, 60000);
    }

    uint64_t spaceNeeded(uint64_t total, uint64_t alreadyDownloaded)
    {
        uint64_t remaining = total > alreadyDownloaded ? total - alreadyDownloaded : 0;
        return remaining + total + margin;
    }

    bool verifyFile(const std::string& path, const PackageFile& file, std::string& error)
    {
        std::string name = displayName(file.url);
        std::error_code ec;
        uint64_t size = fs::file_size(path, ec);
        if (ec) {
            error = "Can't read " + name;
            return false;
        }
        if (file.size > 0 && size != file.size) {
            error = name + " is " + describeSize(size) + " but should be " + describeSize(file.size);
            return false;
        }
        if (!file.sha256.empty()) {
            if (sha256File(path) != file.sha256) {
                LOG_INFO("Downloads", name + ": checksum mismatch");
                error = name + " doesn't match its checksum: it's damaged, or changed on the server";
                return false;
            }
            LOG_INFO("Downloads", name + ": checksum verified");
        } else {
            LOG_INFO("Downloads", name + ": no checksum published");
        }
        return true;
    }

    Downloader::Downloader(Http* http, const std::string& downloadsFolder)
        : http_(http)
        , folder_(downloadsFolder)
    {
    }

    bool Downloader::fetch(const Package& package, const Progress& progress, Result& result)
    {
        result = Result();
        if (!isValidId(package.id)) {
            result.error = "Invalid package id: " + package.id;
            return false;
        }
        fs::path folder = fs::path(folder_) / package.id;

        // Where each file goes, and how much of it is here already
        std::vector<fs::path> finals(package.files.size());
        std::set<fs::path> keep;
        uint64_t total = 0;
        uint64_t already = 0;
        bool sizesKnown = true;
        for (size_t i = 0; i < package.files.size(); ++i) {
            const PackageFile& file = package.files[i];
            total += file.size;
            sizesKnown = sizesKnown && file.size > 0;
            if (!isHttpsUrl(file.url)) {
                result.error = displayName(file.url) + " would be downloaded without https://, which RetroFE doesn't do";
                return false;
            }
            Sha256 key;
            std::string identity = file.url + "|" + std::to_string(file.size) + "|" + file.sha256
                                 + "|" + (file.crc32 ? std::to_string(*file.crc32) : "");
            key.update(identity.data(), identity.size());
            finals[i] = folder / (std::to_string(i) + "-" + key.hex().substr(0, 12));
            fs::path part = finals[i];
            part += ".part";
            fs::path validator = part;
            validator += ".validator";
            keep.insert(finals[i]);
            keep.insert(part);
            keep.insert(validator);
            std::error_code existsError;
            already += fs::exists(finals[i], existsError) ? sizeOf(finals[i]) : sizeOf(part);
        }
        uint64_t remoteTotal = total;
        if (!sizesKnown) total = 0;

        if (!http_) {
            result.error = "Downloading isn't supported on this system yet";
            return false;
        }

        // Earlier versions' leftovers would only take up space
        std::error_code ec;
        if (fs::is_directory(folder, ec)) {
            for (auto it = fs::directory_iterator(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
                if (!keep.count(it->path())) {
                    fs::remove_all(it->path(), ec);
                }
            }
        }

        {
            fs::create_directories(folder, ec);
            if (ec) {
                result.error = "Could not create " + folder.string();
                return false;
            }
            uint64_t available = 0;
            bool known = false;
            if (freeSpace) {
                known = freeSpace(folder.string(), available);
            }
            else {
                fs::space_info space = fs::space(folder, ec);
                known = !ec;
                available = space.available;
            }
            uint64_t needed = spaceNeeded(remoteTotal, already);
            if (known && remoteTotal > 0 && available < needed) {
                result.error = "Not enough free space: " + package.name + " needs " + describeSize(needed)
                             + " and the drive has " + describeSize(available);
                return false;
            }
        }

        uint64_t done = 0;
        for (size_t i = 0; i < package.files.size(); ++i) {
            const PackageFile& file = package.files[i];
            std::string problem;
            if (fs::exists(finals[i], ec) && verifyFile(finals[i].string(), file, problem)) {
                result.files.push_back(finals[i].string());
                done += sizeOf(finals[i]);
                if (progress && !progress(done, total)) {
                    result.cancelled = true;
                    result.error = "Cancelled";
                    return false;
                }
                continue;
            }
            fs::remove(finals[i], ec);

            fs::path part = finals[i];
            part += ".part";
            if (!fetchFile(file, part.string(), done, total, progress, result)) {
                return false;
            }
            fs::rename(part, finals[i], ec);
            if (ec) {
                result.error = "Could not finish " + displayName(file.url) + ": " + ec.message();
                return false;
            }
            result.files.push_back(finals[i].string());
            done += sizeOf(finals[i]);
        }
        return true;
    }

    bool Downloader::fetchFile(const PackageFile& file, const std::string& part, uint64_t done, uint64_t total,
                               const Progress& progress, Result& result)
    {
        // What the server said identifies the version the partial file is of
        std::string validatorFile = part + ".validator";
        int attempt = 0;
        while (true) {
            std::error_code ec;
            bool exists = fs::exists(part, ec);
            uint64_t partSize = exists ? sizeOf(part) : 0;
            Resume plan = planResume(exists, partSize, file.size);
            if (plan == Resume::Discard) {
                fs::remove(part, ec);
                partSize = 0;
            }
            else if (plan == Resume::Fresh) {
                partSize = 0;
            }

            bool continued = false;
            if (plan != Resume::Complete) {
                Http::Transfer transfer;
                if (partSize > 0) {
                    std::ifstream in(validatorFile, std::ios::binary);
                    std::getline(in, transfer.validator);
                }
                bool noSpace = false;
                auto report = [&](uint64_t received, uint64_t responseTotal) {
                    uint64_t effectiveTotal = total ? total : (responseTotal ? done + responseTotal : 0);
                    if (!total && responseTotal && !noSpace) {
                        uint64_t available = 0;
                        std::error_code spaceError;
                        fs::path folder = fs::path(part).parent_path();
                        bool known = freeSpace ? freeSpace(folder.string(), available) : false;
                        if (!freeSpace) { auto space = fs::space(folder, spaceError); known = !spaceError; available = space.available; }
                        if (known && available < spaceNeeded(responseTotal, received)) {
                            noSpace = true;
                            result.error = "Not enough free space for " + displayName(file.url);
                            return false;
                        }
                    }
                    return !progress || progress(done + received, effectiveTotal);
                };
                bool ok = http_->download(file.url, part, partSize, report, transfer);
                if (!transfer.validator.empty()) {
                    std::ofstream out(validatorFile, std::ios::binary | std::ios::trunc);
                    out << transfer.validator;
                }
                else {
                    fs::remove(validatorFile, ec);
                }
                if (!ok) {
                    if (noSpace) return false;
                    if (transfer.cancelled) {
                        result.cancelled = true;
                        result.error = "Cancelled";
                        return false;
                    }
                    if (transfer.retry && ++attempt < tries) {
                        if (!wait(backoffDelay(attempt), done + sizeOf(part), total, progress)) {
                            result.cancelled = true;
                            result.error = "Cancelled";
                            return false;
                        }
                        continue;
                    }
                    result.error = displayName(file.url) + ": " + transfer.error;
                    return false;
                }
                continued = transfer.resumed;
            }

            std::string problem;
            if (verifyFile(part, file, problem)) {
                fs::remove(validatorFile, ec);
                return true;
            }
            fs::remove(part, ec);
            fs::remove(validatorFile, ec);
            // A continued download may have joined two different files;
            // only a download from the start proves the file itself is wrong
            if ((continued || plan == Resume::Complete) && ++attempt < tries) {
                continue;
            }
            result.error = problem;
            result.mismatch = true;
            return false;
        }
    }

    bool Downloader::wait(int milliseconds, uint64_t received, uint64_t total, const Progress& progress)
    {
        if (sleep) {
            sleep(milliseconds);
            return !progress || progress(received, total);
        }
        auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
        while (std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            if (progress && !progress(received, total)) {
                return false;
            }
        }
        return true;
    }

    void Downloader::discard(const std::string& id)
    {
        if (!isValidId(id)) return;
        std::error_code ec;
        fs::remove_all(fs::path(folder_) / id, ec);
    }
}
