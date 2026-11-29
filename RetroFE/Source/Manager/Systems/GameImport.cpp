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
#include "GameImport.h"
#include "../../Library/ConfFile.h"
#include "../../Library/Files.h"
#include "../../Library/MetadataOverrides.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#elif defined(__linux__)
#include <cerrno>
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
namespace
{
    // Publish without replacing a file that appeared while we were copying.
    bool publish(const fs::path& from, const fs::path& into)
    {
#ifdef _WIN32
        if (MoveFileExW(from.c_str(), into.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
        auto error = GetLastError();
        if (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS) return false;
        throw fs::filesystem_error("Could not finish the copy", from, into, std::error_code(static_cast<int>(error), std::system_category()));
#else
#if defined(__linux__) && defined(SYS_renameat2)
        if (syscall(SYS_renameat2, AT_FDCWD, from.c_str(), AT_FDCWD, into.c_str(), 1 /* RENAME_NOREPLACE */) == 0) return true;
        if (errno == EEXIST) return false;
        if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP)
            throw fs::filesystem_error("Could not finish the copy", from, into, std::error_code(errno, std::generic_category()));
#endif
        std::error_code ec;
        fs::create_hard_link(from, into, ec);
        if (ec == std::errc::file_exists) return false;
        if (ec) throw fs::filesystem_error("Could not finish the copy", from, into, ec);
        fs::remove(from);
        return true;
#endif
    }

    std::string lower(std::string s)
    {
        for (char& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        return s;
    }
    bool below(const fs::path& path)
    {
        if (path.empty() || path.is_absolute() || path.has_root_name()) return false;
        for (const auto& part : path) if (part == "..") return false;
        return true;
    }
    std::vector<fs::path> references(const fs::path& path)
    {
        std::vector<fs::path> result;
        std::string ext = lower(path.extension().string());
        if (ext != ".cue" && ext != ".gdi" && ext != ".m3u") return result;
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream row(line);
            std::string name, word;
            if (ext == ".cue") {
                row >> word;
                if (lower(word) != "file") continue;
                row >> std::quoted(name);
            }
            else if (ext == ".gdi") {
                int track, type, sector;
                uint64_t lba;
                if (!(row >> track >> lba >> type >> sector >> std::quoted(name))) continue;
            }
            else {
                size_t first = line.find_first_not_of(" \t\r");
                if (first == std::string::npos || line[first] == '#') continue;
                name = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
            }
            std::replace(name.begin(), name.end(), '\\', '/');
            if (!name.empty()) result.emplace_back(name);
        }
        return result;
    }
}

Manager::GameImport::~GameImport() { stop(); }
void Manager::GameImport::stop()
{
    stop_ = true;
    if (worker_.joinable()) worker_.join();
}
void Manager::GameImport::reset()
{
    stop();
    std::lock_guard<std::mutex> lock(mutex_);
    unsigned generation = status_.generation + 1;
    status_ = {};
    status_.generation = generation;
}
Manager::GameImport::Status Manager::GameImport::status() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}
void Manager::GameImport::start(Request request, bool copy)
{
    stop();
    stop_ = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        unsigned generation = status_.generation + 1;
        Status previous = status_;
        status_ = {};
        if (copy) {
            status_.found = previous.found;
            status_.metadataFound = previous.metadataFound;
            status_.metadataDescription = previous.metadataDescription;
            status_.artworkFound = previous.artworkFound;
            status_.systemArtwork = previous.systemArtwork;
            status_.artworkGames = previous.artworkGames;
        }
        status_.generation = generation;
        status_.running = true;
        status_.copying = copy;
        status_.message = "Counting games...";
    }
    worker_ = std::thread([this, request, copy] {
        Status done = run(request, copy, stop_, {}, [this](const std::string& message) {
            std::lock_guard<std::mutex> lock(mutex_);
            status_.message = message;
            status_.generation++;
        }, [this](uintmax_t handled, uintmax_t total) {
            std::lock_guard<std::mutex> lock(mutex_);
            status_.bytesHandled = handled; status_.bytesToCopy = total; status_.generation++;
        }, [this](size_t handled, size_t total) {
            std::lock_guard<std::mutex> lock(mutex_);
            status_.filesHandled = handled; status_.filesToCopy = total; status_.generation++;
        });
        std::lock_guard<std::mutex> lock(mutex_);
        done.generation = status_.generation + 1;
        status_ = std::move(done);
    });
}

Manager::GameImport::Status Manager::GameImport::run(const Request& r, bool copy, std::atomic<bool>& stop,
                                                     Space space, Progress progress, std::function<void(uintmax_t, uintmax_t)> counts,
                                                     std::function<void(size_t, size_t)> fileCounts)
{
    Status result;
    result.copying = copy;
    std::vector<std::string> notes;
    fs::path partial;
    try {
        fs::path from = r.from.lexically_normal();
        if (from.filename().empty()) from = from.parent_path();
        if (!fs::is_directory(from)) throw std::runtime_error("Choose a folder that can be read.");
        std::vector<fs::path> games;
        auto accept = [&](const fs::directory_entry& entry) {
            if (stop || entry.is_symlink() || !entry.is_regular_file()) return;
            std::string ext = entry.path().extension().string();
            if (!ext.empty()) ext.erase(0, 1);
            if (std::find(r.extensions.begin(), r.extensions.end(), ext) != r.extensions.end()) games.push_back(entry.path());
        };
        if (r.subfolders) {
            for (fs::recursive_directory_iterator it(r.from), end; it != end && !stop; ++it) accept(*it);
        }
        else for (const auto& entry : fs::directory_iterator(r.from)) { if (stop) break; accept(entry); }
        std::sort(games.begin(), games.end());
        result.found = games.size();
        // Artwork is indexed by the item filename stem, including for recursive games.
        fs::path medium, system;
        std::error_code scanError;
        try {
        for (const auto& entry : fs::directory_iterator(from.parent_path(), scanError)) {
            if (!entry.is_directory() || entry.is_symlink()) continue;
            std::string name;
            if (!Library::narrowName(entry.path().filename(), name)) continue;
            name = lower(name);
            if (name == "medium_artwork") medium = entry.path();
            if (name == "system_artwork") system = entry.path();
        }
        } catch (const std::exception& e) {
            notes.push_back(std::string("The artwork folders could not be read: ") + e.what());
        }
        result.artworkFound = !medium.empty() || !system.empty();
        result.systemArtwork = !system.empty();
        std::set<std::string> names, withArt;
        for (const auto& game : games) names.insert(lower(game.stem().string()));
        struct Artwork { fs::path source, target, root; };
        std::vector<Artwork> artwork;
        // An artwork folder that can't be read is reported; the games are still copied
        try {
            if (!medium.empty()) for (const auto& type : fs::directory_iterator(medium)) {
                if (stop) break;
                if (!type.is_directory() || type.is_symlink()) continue;
                std::string typeName;
                if (!Library::narrowName(type.path().filename(), typeName)) { result.artworkUnusable++; continue; }
                fs::path root = r.mediaPath ? r.mediaPath(typeName, false) : fs::path();
                for (const auto& item : fs::directory_iterator(type.path())) {
                    if (stop) break;
                    if (item.is_symlink()) continue;
                    bool directory = item.is_directory();
                    if (!directory && !item.is_regular_file()) continue;
                    std::string name;
                    if (!Library::narrowName(directory ? item.path().filename() : item.path().stem(), name)) { result.artworkUnusable++; continue; }
                    name = lower(name);
                    bool match = names.count(name) != 0;
                    if (match) withArt.insert(name);
                    auto collect = [&](const fs::path& file, const fs::path& relative) {
                        std::string usable;
                        if (!Library::narrowName(relative, usable)) { result.artworkUnusable++; return; }
                        if (match) artwork.push_back({ file, root / relative, root });
                        else result.artworkLeft++;
                    };
                    if (directory) {
                        for (fs::recursive_directory_iterator it(item.path()), end; it != end && !stop; ++it) {
                            if (it->is_symlink()) { if (it->is_directory()) it.disable_recursion_pending(); continue; }
                            if (it->is_regular_file()) collect(it->path(), it->path().lexically_relative(type.path()));
                        }
                    } else collect(item.path(), item.path().filename());
                }
            }
            for (const auto& game : games) if (withArt.count(lower(game.stem().string()))) result.artworkGames++;
            if (!system.empty()) {
                fs::path root = r.mediaPath ? r.mediaPath("", true) : fs::path();
                for (fs::recursive_directory_iterator it(system), end; it != end && !stop; ++it) {
                    if (it->is_symlink()) { if (it->is_directory()) it.disable_recursion_pending(); continue; }
                    if (it->is_regular_file()) {
                        fs::path relative = it->path().lexically_relative(system);
                        std::string usable;
                        if (!Library::narrowName(relative, usable)) { result.artworkUnusable++; continue; }
                        artwork.push_back({ it->path(), root / relative, root });
                    }
                }
            }
        }
        catch (const std::exception& e) {
            artwork.clear();
            if (notes.size() < 6) notes.push_back(std::string("The artwork couldn't be read, so none is copied: ") + e.what());
        }
        struct Metadata { fs::path source, target, root; };
        std::vector<Metadata> metadata;
        fs::path collection = from.parent_path();
        fs::path collections = collection.parent_path();
        std::string collectionsName;
        if (Library::narrowName(collections.filename(), collectionsName) && lower(collectionsName) == "collections") {
            fs::path sourceRoot = collections.parent_path(), metaRoot;
            std::vector<fs::path> roots{ sourceRoot };
            std::string parentName;
            if (Library::narrowName(sourceRoot.parent_path().filename(), parentName) && lower(parentName) == "content")
                roots.push_back(sourceRoot.parent_path().parent_path() / "appdata" / sourceRoot.filename());
            try {
                for (const auto& root : roots) {
                    if (fs::is_directory(root / "meta/hyperlist") || fs::is_directory(root / "meta/mamelist")) { metaRoot = root; break; }
                }
                if (!metaRoot.empty()) {
                    std::string sourceType = collection.filename().string();
                    Library::ConfLayers settings((metaRoot / "collections" / collection.filename()).string(), Library::ConfLayers::collectionFileNames());
                    settings.load();
                    if (settings.has("metadata.type") && !settings.get("metadata.type").empty()) sourceType = settings.get("metadata.type");
                    else if (metaRoot != sourceRoot) {
                        Library::ConfLayers fallback(collection.string(), Library::ConfLayers::collectionFileNames());
                        fallback.load();
                        if (fallback.has("metadata.type") && !fallback.get("metadata.type").empty()) sourceType = fallback.get("metadata.type");
                    }
                    for (const char* folder : { "hyperlist", "mamelist" }) {
                        fs::path dir = metaRoot / "meta" / folder;
                        if (!fs::exists(dir)) continue;
                        for (const auto& entry : fs::directory_iterator(dir)) {
                            std::string extension;
                            if (!entry.is_regular_file() || !Library::narrowName(entry.path().extension(), extension) || lower(extension) != ".xml") continue;
                            std::string stem;
                            if (!Library::narrowName(entry.path().stem(), stem)) continue;
                            size_t dot = stem.find('.');
                            if (stem.substr(0, dot) != sourceType) continue;
                            fs::path relative = fs::path("meta") / folder / entry.path().filename();
                            if (!result.metadataDescription.empty()) result.metadataDescription += ", ";
                            result.metadataDescription += relative.generic_string();
                            std::string targetName = r.metadataType + (dot == std::string::npos ? "" : stem.substr(dot)) + ".xml";
                            fs::path targetRoot = r.installRoot / "meta" / folder;
                            metadata.push_back({ entry.path(), targetRoot / targetName, targetRoot });
                        }
                    }
                    result.metadataFound = !metadata.empty();
                }
            } catch (const std::exception& e) {
                metadata.clear(); result.metadataFound = false; result.metadataDescription.clear();
                notes.push_back(std::string("The metadata couldn't be read, so none is copied: ") + e.what());
            }
        }
        if (!metadata.empty() && (r.metadataType.empty() || r.metadataType.find_first_of("./\\") != std::string::npos)) {
            metadata.clear(); result.metadataFound = false; result.metadataDescription.clear();
            notes.push_back("Titles and years cannot be copied because the destination metadata type cannot match a metadata filename.");
        }
        if (!copy) {
            result.message = std::to_string(result.found) + (result.found == 1 ? " game found" : " games found");
            for (const auto& note : notes) result.message += " " + note;
            return result;
        }
        if (stop) { result.message = "Stopped. No games were copied."; return result; }
        struct File { fs::path source, target; bool game; bool art = false; fs::path root; bool meta = false; };
        std::vector<File> files;
        std::map<std::string, fs::path> targets;
        std::set<std::pair<fs::path, fs::path>> visited;
        std::function<void(fs::path, fs::path, bool)> add = [&](fs::path source, fs::path target, bool game) {
            if (stop) return;
            source = source.lexically_normal();
            target = target.lexically_normal();
            if (!visited.emplace(source, target).second) {
                if (game) for (auto& file : files) if (file.source == source && file.target == target) file.game = true;
                return;
            }
            if (!fs::is_regular_file(source) || fs::is_symlink(source)) {
                result.missing++; if (notes.size() < 6) notes.push_back("Missing: " + source.string()); return;
            }
            // Windows filenames collide regardless of case, also when preparing on Linux.
            std::string key = lower(target.lexically_normal().generic_string());
            auto existing = targets.find(key);
            if (existing != targets.end()) {
                if (fs::file_size(existing->second) == fs::file_size(source)) result.already++;
                else { result.conflicts++; if (notes.size() < 6) notes.push_back("Kept existing, skipped: " + source.string()); }
                return;
            }
            targets[key] = source;
            files.push_back({ source, target, game, false, {} });
            for (const auto& ref : references(source)) {
                if (!below(ref)) {
                    result.missing++; if (notes.size() < 6) notes.push_back("Reference outside its folder: " + ref.string()); continue;
                }
                fs::path candidate = source.parent_path() / ref;
                fs::path relative = fs::weakly_canonical(candidate).lexically_relative(fs::weakly_canonical(source.parent_path()));
                if (!below(relative)) {
                    result.missing++; if (notes.size() < 6) notes.push_back("Reference outside its folder: " + ref.string()); continue;
                }
                add(candidate, target.parent_path() / ref, false);
            }
        };
        for (const auto& game : games) add(game, r.into / (r.hierarchy ? game.lexically_relative(from) : game.filename()), true);
        if (r.copyArtwork && r.mediaPath) for (const auto& art : artwork) {
            std::string key = lower(art.target.lexically_normal().generic_string());
            auto existing = targets.find(key);
            if (existing != targets.end()) {
                if (fs::file_size(existing->second) == fs::file_size(art.source)) result.artworkAlready++;
                else { result.artworkConflicts++; if (notes.size() < 6) notes.push_back("Kept existing, skipped: " + art.source.string()); }
                continue;
            }
            targets[key] = art.source;
            files.push_back({ art.source, art.target, false, true, art.root });
        }
        std::vector<std::string> metadataNotes;
        if (r.copyMetadata && !r.installRoot.empty()) for (const auto& item : metadata) {
            try {
                fs::path same, other;
                if (fs::exists(item.root)) for (const auto& entry : fs::directory_iterator(item.root)) {
                    std::string stem, filename, targetName;
                    if (!entry.is_regular_file() || !Library::narrowName(entry.path().stem(), stem)
                        || !Library::narrowName(entry.path().filename(), filename)
                        || !Library::narrowName(item.target.filename(), targetName)
                        || lower(entry.path().extension().string()) != ".xml"
                        || stem.substr(0, stem.find('.')) != r.metadataType) continue;
#ifdef _WIN32
                    if (lower(filename) == lower(targetName)) same = entry.path();
#else
                    if (filename == targetName) same = entry.path();
#endif
                    else if (other.empty()) other = entry.path();
                }
                fs::path kept = !same.empty() ? same : other;
                if (!kept.empty()) {
                    std::string name = (fs::path("meta") / item.root.filename() / kept.filename()).generic_string();
                    if (!same.empty() && fs::file_size(same) == fs::file_size(item.source)) metadataNotes.push_back(name + " was already there.");
                    else metadataNotes.push_back("kept your " + name + ", which differs, and skipped the one beside the games.");
                    continue;
                }
                files.push_back({ item.source, item.target, false, false, item.root, true });
            } catch (const std::exception& e) {
                if (notes.size() < 6) notes.push_back(std::string("Titles and years skipped: ") + e.what());
            }
        }
        struct Volume { uintmax_t bytes = 0; fs::path probe; bool games = false, art = false, meta = false; };
        std::map<fs::path, Volume> volumes;
        for (const auto& file : files) if (!stop && !fs::exists(file.target)) {
            fs::path destination = fs::absolute(file.target);
            auto& volume = volumes[destination.root_path()];
            uintmax_t size = fs::file_size(file.source);
            if (UINTMAX_MAX - volume.bytes < size) throw std::runtime_error("The files are too large to copy.");
            volume.bytes += size;
            volume.games |= !file.art && !file.meta; volume.art |= file.art; volume.meta |= file.meta;
            if (volume.probe.empty()) volume.probe = destination;
        }
        for (const auto& pair : volumes) if (!stop) {
            const auto& volume = pair.second;
            fs::path probe = volume.probe;
            while (!fs::exists(probe) && probe.has_parent_path() && probe != probe.parent_path()) probe = probe.parent_path();
            uintmax_t available = space ? space(probe) : fs::space(probe).available;
            if (volume.bytes > available) {
                std::string kinds;
                if (volume.games) kinds += "games";
                if (volume.art) kinds += (kinds.empty() ? "" : ", ") + std::string("artwork");
                if (volume.meta) kinds += (kinds.empty() ? "" : ", ") + std::string("titles and years");
                throw std::runtime_error("Not enough free space for the " + kinds + ". Need " + std::to_string(volume.bytes) + " bytes; " + std::to_string(available) + " available.");
            }
        }
        size_t at = 0;
        result.filesToCopy = files.size();
        if (fileCounts) fileCounts(0, files.size());
        for (const auto& file : files) {
            auto size = fs::file_size(file.source);
            if (UINTMAX_MAX - result.bytesToCopy < size) throw std::runtime_error("The files are too large to copy.");
            result.bytesToCopy += size;
        }
        if (counts) counts(0, result.bytesToCopy);
        std::set<fs::path> copiedMetadata;
        for (const auto& file : files) {
            if (stop) break;
            try {
            std::string message = "Copying " + std::to_string(++at) + " of " + std::to_string(files.size()) + ": " + file.source.filename().string();
            result.filesHandled = at;
            if (fileCounts) fileCounts(at, files.size());
            if (progress) progress(message);
            auto skipped = [&] { result.bytesHandled += fs::file_size(file.source); if (counts) counts(result.bytesHandled, result.bytesToCopy); };
            if (file.meta && fs::exists(file.target)) {
                std::string name = (fs::path("meta") / file.root.filename() / file.target.filename()).generic_string();
                if (fs::is_regular_file(file.target) && fs::file_size(file.target) == fs::file_size(file.source)) metadataNotes.push_back(name + " was already there.");
                else metadataNotes.push_back("kept your " + name + ", which differs, and skipped the one beside the games.");
                skipped();
                continue;
            }
            if (fs::exists(file.target)) {
                if (fs::is_regular_file(file.target) && fs::file_size(file.target) == fs::file_size(file.source)) { if (file.art) result.artworkAlready++; else result.already++; }
                else { if (file.art) result.artworkConflicts++; else result.conflicts++; if (notes.size() < 6) notes.push_back("Kept " + file.target.string() + "; skipped " + file.source.string()); }
                skipped();
                continue;
            }
            fs::path relative = fs::weakly_canonical(file.target).lexically_relative(fs::weakly_canonical((file.art || file.meta) ? file.root : r.into));
            if (!below(relative)) throw std::runtime_error(std::string(file.art ? "Destination leaves the artwork folder: " : file.meta ? "Destination leaves the titles and years folder: " : "Destination leaves the games folder: ") + file.target.string());
            fs::create_directories(file.target.parent_path());
            fs::path temporary = file.target;
            temporary += ".retrofe-part";
            if (fs::exists(temporary)) throw std::runtime_error("A partial file already exists: " + temporary.string());
            partial = temporary;
            std::ifstream in(file.source, std::ios::binary);
            std::ofstream out(partial, std::ios::binary);
            if (!in || !out) throw std::runtime_error("Could not open " + file.source.string() + " for copying.");
            std::array<char, 256 * 1024> buffer;
            while (!stop && in) {
                in.read(buffer.data(), buffer.size());
                out.write(buffer.data(), in.gcount());
                if (!out || in.bad()) throw std::runtime_error("Could not copy " + file.source.string());
                result.bytesHandled += static_cast<uintmax_t>(in.gcount());
                if (counts) counts(result.bytesHandled, result.bytesToCopy);
                if (progress) progress(message);
            }
            out.close();
            if (!out) throw std::runtime_error("Could not finish " + file.target.string());
            if (stop) { fs::remove(partial); partial.clear(); break; }
            if (!publish(partial, file.target)) {
                fs::remove(partial); partial.clear();
                if (file.meta) metadataNotes.push_back("kept your " + file.target.filename().string() + ", which differs, and skipped the one beside the games.");
                else if (file.art) result.artworkConflicts++; else result.conflicts++;
                if (notes.size() < 6) notes.push_back("Kept " + file.target.string() + "; skipped " + file.source.string());
                continue;
            }
            partial.clear();
            result.changed = true;
            if (file.game) result.copied++;
            if (file.art) result.artworkCopied++;
            if (file.meta) {
                copiedMetadata.insert(file.target);
                std::string error;
                if (!Library::MetadataOverrides::requestImport(r.installRoot.string(), error) && notes.size() < 6) notes.push_back(error);
            }
            if (file.meta) metadataNotes.push_back("copied " + (fs::path("meta") / file.root.filename() / file.target.filename()).generic_string() + ".");
            } catch (const std::exception& e) {
                if (!partial.empty()) { std::error_code ec; fs::remove(partial, ec); partial.clear(); }
                if (!file.art && !file.meta) throw;
                if (file.art) result.artworkConflicts++;
                if (notes.size() < 6) notes.push_back(std::string(file.art ? "Artwork skipped: " : "Titles and years skipped: ") + e.what());
            }
        }
        std::string destination = r.destinationLabel.empty() ? r.into.string() : r.destinationLabel;
        if (!stop && result.copied == 0 && result.already > 0 && result.conflicts == 0 && result.missing == 0) {
            result.message = "No new games: " + (result.already == 1 ? std::string("1 is") : "all " + std::to_string(result.already) + " are")
                + " already in " + destination + ".";
        }
        else {
            result.message = std::string(stop ? "Stopped. " : "") + "Copied " + std::to_string(result.copied)
                + (result.copied == 1 ? " game into " : " games into ") + destination;
            if (result.already > 0) result.message += "; " + std::to_string(result.already) + (result.already == 1 ? " was already there" : " were already there");
            if (result.conflicts > 0) result.message += "; " + std::to_string(result.conflicts)
                + (result.conflicts == 1 ? " has the name of a different file already there, so it was skipped" : " have the names of different files already there, so they were skipped");
            if (result.missing > 0) result.message += "; " + std::to_string(result.missing)
                + (result.missing == 1 ? " file a game refers to is missing" : " files games refer to are missing");
            result.message += ".";
        }
        if (r.copyArtwork && result.artworkFound) {
            result.message += " Artwork: copied " + std::to_string(result.artworkCopied) + (result.artworkCopied == 1 ? " file" : " files");
            if (result.artworkAlready > 0) result.message += "; " + std::to_string(result.artworkAlready) + (result.artworkAlready == 1 ? " was already there" : " were already there");
            if (result.artworkConflicts > 0) result.message += "; " + std::to_string(result.artworkConflicts)
                + (result.artworkConflicts == 1 ? " has the name of a different file already there, so it was skipped" : " have the names of different files already there, so they were skipped");
            if (result.artworkLeft > 0) result.message += "; " + std::to_string(result.artworkLeft)
                + (result.artworkLeft == 1 ? " file for other games was left" : " files for other games were left");
            result.message += ".";
        }
        if (result.artworkUnusable) result.message += " " + std::to_string(result.artworkUnusable) + " artwork files with names RetroFE can't use were left.";
        for (const auto& note : metadataNotes) result.message += " Titles and years: " + note;
    }
    catch (const std::exception& e) {
        result.message = result.copied ? "Copied " + std::to_string(result.copied) + " games before the error. " + e.what() : e.what();
        if (!partial.empty()) { std::error_code ec; fs::remove(partial, ec); }
    }
    for (const auto& note : notes) result.message += " " + note;
    return result;
}
