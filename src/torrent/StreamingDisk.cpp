#include "StreamingDisk.h"

#include <algorithm>
#include <boost/asio/post.hpp>
#include <cstring>
#include <libtorrent/add_torrent_params.hpp>
#include <libtorrent/disk_interface.hpp>
#include <libtorrent/file_storage.hpp>
#include <libtorrent/hasher.hpp>
#include <libtorrent/peer_request.hpp>
#include <libtorrent/session.hpp>
#include <map>
#include <string_view>
#include <utility>

namespace bitfly {
namespace {
namespace lt = libtorrent;
using Index = lt::storage_index_t;
using Piece = lt::piece_index_t;
using Error = lt::storage_error;
using Priorities = lt::aux::vector<lt::download_priority_t, lt::file_index_t>;
using Completion = std::function<void(const Error&)>;
constexpr int SessionStorageBytes = 512 * 1024 * 1024;

Error failure(boost::system::errc::errc_t code, lt::operation_t operation) {
    return Error(boost::system::errc::make_error_code(code), operation);
}

// All disk_interface requests run on libtorrent's network thread. Regular
// torrents retain the platform disk backend, its handles and its worker threads.
// Volatile torrents use isolated, zero-initialized pieces (including pad bytes).
// Only libtorrent decides when the resulting data has passed its hashes.
class StreamingDisk final : public lt::disk_interface, public lt::buffer_allocator_interface {
    struct Storage {
        const lt::file_storage& files;
        std::map<Piece, std::vector<char>> pieces;
        int bytes = 0;

        lt::span<const char> read(Piece piece, int start, int length, Error& error) const {
            auto it = pieces.find(piece);
            if (it == pieces.end() || start < 0 || length <= 0 ||
                start > int(it->second.size()) - length) {
                error = failure(boost::system::errc::io_error, lt::operation_t::file_read);
                return {};
            }
            return {it->second.data() + start, length};
        }
    };

    lt::io_context& io;
    std::unique_ptr<lt::disk_interface> disk;
    std::map<Index, Storage> stores;
    // The native backend uses dense indices starting at zero. BitFly admits
    // at most 256 simultaneous torrents, so allocate from the opposite end.
    std::uint32_t nextIndex = 0xffffffffu;
    int bytes = 0;

    template <class Handler, class... Args> void complete(Handler handler, Args... args) {
        if (handler)
            boost::asio::post(io,
                              [handler = std::move(handler), ... args = std::move(args)]() mutable {
                                  handler(std::move(args)...);
                              });
    }

    void discard(Storage& store) {
        bytes -= store.bytes;
        store.bytes = 0;
        store.pieces.clear();
    }

  public:
    StreamingDisk(lt::io_context& context, const lt::settings_interface& settings,
                  lt::counters& counters)
        : io(context), disk(lt::default_disk_io_constructor(context, settings, counters)) {}

    lt::storage_holder new_torrent(const lt::storage_params& params,
                                   const std::shared_ptr<void>& owner) override {
        const std::string_view path(params.path);
        if (path.substr(path.find_last_of("/\\") + 1) != VolatileDirectory)
            return disk->new_torrent(params, owner);
        const Index index(nextIndex--);
        stores.emplace(index, Storage{params.files, {}});
        return {index, *this};
    }

    void remove_torrent(Index index) override {
        auto& store = stores.at(index);
        discard(store);
        stores.erase(index);
    }

    void async_read(Index index, const lt::peer_request& r,
                    std::function<void(lt::disk_buffer_holder, const Error&)> handler,
                    lt::disk_job_flags_t flags) override {
        if (!stores.contains(index))
            return disk->async_read(index, r, std::move(handler), flags);
        Error error;
        const auto data = stores.at(index).read(r.piece, r.start, r.length, error);
        lt::disk_buffer_holder block;
        if (!error) {
            // The peer may retain the buffer after a recheck or removal.
            block = lt::disk_buffer_holder(*this, new char[r.length], r.length);
            std::memcpy(block.data(), data.data(), r.length);
        }
        complete(std::move(handler), std::move(block), error);
    }

    void free_disk_buffer(char* buffer) override {
        delete[] buffer;
    }

    bool async_write(Index index, const lt::peer_request& r, const char* data,
                     std::shared_ptr<lt::disk_observer> observer, Completion handler,
                     lt::disk_job_flags_t flags) override {
        if (!stores.contains(index))
            return disk->async_write(index, r, data, std::move(observer), std::move(handler),
                                     flags);
        auto& store = stores.at(index);
        const int size = store.files.piece_size(r.piece);
        Error error;
        if (r.start < 0 || r.length <= 0 || r.start > size - r.length) {
            error = failure(boost::system::errc::invalid_argument, lt::operation_t::file_write);
        } else if (!store.pieces.contains(r.piece) && (size > StreamStorageBytes - store.bytes ||
                                                       size > SessionStorageBytes - bytes)) {
            error = failure(boost::system::errc::not_enough_memory, lt::operation_t::file_write);
        } else {
            auto [it, created] = store.pieces.try_emplace(r.piece, size);
            if (created) {
                bytes += size;
                store.bytes += size;
            }
            std::memcpy(it->second.data() + r.start, data, r.length);
        }
        complete(std::move(handler), error);
        return false;
    }

    void
    async_hash(Index index, Piece piece, lt::span<lt::sha256_hash> blocks,
               lt::disk_job_flags_t flags,
               std::function<void(Piece, const lt::sha1_hash&, const Error&)> handler) override {
        if (!stores.contains(index))
            return disk->async_hash(index, piece, blocks, flags, std::move(handler));
        Error error;
        const auto& store = stores.at(index);
        const auto data = store.read(piece, 0, store.files.piece_size(piece), error);
        lt::sha1_hash hash;
        if (!error && (flags & v1_hash))
            hash = lt::hasher(data).final();
        if (!error && !blocks.empty()) {
            const int size = store.files.piece_size2(piece);
            for (int offset = 0; offset < size; offset += lt::default_block_size) {
                const int length = std::min(lt::default_block_size, size - offset);
                blocks[offset / lt::default_block_size] =
                    lt::hasher256(data.subspan(offset, length)).final();
            }
        }
        complete(std::move(handler), piece, hash, error);
    }

    void
    async_hash2(Index index, Piece piece, int offset, lt::disk_job_flags_t flags,
                std::function<void(Piece, const lt::sha256_hash&, const Error&)> handler) override {
        if (!stores.contains(index))
            return disk->async_hash2(index, piece, offset, flags, std::move(handler));
        Error error;
        const auto& store = stores.at(index);
        const int size = std::min(lt::default_block_size, store.files.piece_size2(piece) - offset);
        const auto block = store.read(piece, offset, size, error);
        auto hash = error ? lt::sha256_hash{} : lt::hasher256(block).final();
        complete(std::move(handler), piece, hash, error);
    }

    void async_check_files(Index index, const lt::add_torrent_params* resume,
                           lt::aux::vector<std::string, lt::file_index_t> links,
                           std::function<void(lt::status_t, const Error&)> handler) override {
        if (!stores.contains(index))
            return disk->async_check_files(index, resume, std::move(links), std::move(handler));
        // force_recheck disconnects peers and forgets all HAVE bits before
        // this callback. Never drop live data behind libtorrent's back.
        discard(stores.at(index));
        complete(std::move(handler), lt::status_t::no_error, Error{});
    }

    void async_delete_files(Index index, lt::remove_flags_t flags, Completion handler) override {
        if (!stores.contains(index))
            return disk->async_delete_files(index, flags, std::move(handler));
        discard(stores.at(index));
        complete(std::move(handler), Error{});
    }

    void async_set_file_priority(Index index, Priorities values,
                                 std::function<void(const Error&, Priorities)> handler) override {
        if (!stores.contains(index))
            return disk->async_set_file_priority(index, std::move(values), std::move(handler));
        complete(std::move(handler), Error{}, std::move(values));
    }

    void async_clear_piece(Index index, Piece piece, std::function<void(Piece)> handler) override {
        if (!stores.contains(index))
            return disk->async_clear_piece(index, piece, std::move(handler));
        complete(std::move(handler), piece);
    }

    void async_release_files(Index index, std::function<void()> handler) override {
        if (!stores.contains(index))
            return disk->async_release_files(index, std::move(handler));
        complete(std::move(handler));
    }

    void async_stop_torrent(Index index, std::function<void()> handler) override {
        if (!stores.contains(index))
            return disk->async_stop_torrent(index, std::move(handler));
        complete(std::move(handler));
    }

    void async_move_storage(
        Index index, std::string path, lt::move_flags_t flags,
        std::function<void(lt::status_t, const std::string&, const Error&)> handler) override {
        if (!stores.contains(index))
            return disk->async_move_storage(index, std::move(path), flags, std::move(handler));
        complete(
            std::move(handler), lt::status_t::fatal_disk_error, std::move(path),
            failure(boost::system::errc::operation_not_supported, lt::operation_t::file_rename));
    }

    void async_rename_file(
        Index index, lt::file_index_t file, std::string name,
        std::function<void(const std::string&, lt::file_index_t, const Error&)> handler) override {
        if (!stores.contains(index))
            return disk->async_rename_file(index, file, std::move(name), std::move(handler));
        complete(
            std::move(handler), std::move(name), file,
            failure(boost::system::errc::operation_not_supported, lt::operation_t::file_rename));
    }

    std::vector<lt::open_file_state> get_status(Index index) const override {
        if (stores.contains(index))
            return {};
        return disk->get_status(index);
    }

    void settings_updated() override {
        disk->settings_updated();
    }
    void submit_jobs() override {
        disk->submit_jobs();
    }
    void abort(bool wait) override {
        disk->abort(wait);
    }
    void update_stats_counters(lt::counters& stats) const override {
        disk->update_stats_counters(stats);
    }
};
} // namespace

std::unique_ptr<libtorrent::disk_interface>
makeStreamingDisk(libtorrent::io_context& context, const libtorrent::settings_interface& settings,
                  libtorrent::counters& counters) {
    return std::make_unique<StreamingDisk>(context, settings, counters);
}
} // namespace bitfly
