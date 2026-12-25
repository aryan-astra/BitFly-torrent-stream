#pragma once

#include <libtorrent/session_params.hpp>

namespace bitfly {

inline constexpr char VolatileDirectory[] = ".bitfly-stream";
inline constexpr int StreamStorageBytes = 96 * 1024 * 1024;

std::unique_ptr<libtorrent::disk_interface> makeStreamingDisk(libtorrent::io_context&,
                                                              const libtorrent::settings_interface&,
                                                              libtorrent::counters&);

} // namespace bitfly
