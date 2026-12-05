from pathlib import Path
import sys

source = Path("gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.cpp")
backup = Path("scratch/c116d-vk_rasterizer.original")
original = backup.read_bytes() if backup.exists() else source.read_bytes()
needle = b"    if (FrameCapture::Active()) {\n        const auto* ps = pipeline->GetStages()[u32(Shader::SwStage::Fragment)];"
hook = rb'''    // C116d: capture only the SRT bytes read by the observed #48 walker.
    {
        static std::atomic<bool> captured{false};
        const u64 frame = VideoCore::g_guest_frames.load(std::memory_order_relaxed);
        const auto* ps = pipeline->GetStages()[u32(Shader::SwStage::Fragment)];
        if (!captured.load() && frame >= 828 && ps && ps->pgm_hash == 0x3371ae8d &&
            vs_info.pgm_hash == 0xf585649d && num_indices == 4) {
            const auto& ud = regs.ps_program.user_data;
            const u64 address = (u64(ud[12]) | (u64(ud[13]) << 32)) & 0xffffffffffffULL;
            std::array<u32, 52> table{};
            SIZE_T read = 0;
            if (address != 0 && address % alignof(u32) == 0 &&
                memory->IsValidGpuMapping(address, sizeof(table)) &&
                memory->ClampRangeSize(address, sizeof(table)) == sizeof(table) &&
                ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                                  table.data(), sizeof(table), &read) && read == sizeof(table) &&
                !captured.exchange(true)) {
                std::fprintf(stderr, "[C116d] frame=%llu vs=f585649d ps=3371ae8d root=12 address=%llx\n",
                             static_cast<unsigned long long>(frame),
                             static_cast<unsigned long long>(address));
                std::fprintf(stderr, "[C116d] ud:");
                for (u32 word : ud) std::fprintf(stderr, " %08x", word);
                std::fprintf(stderr, "\n[C116d] srt:");
                for (u32 word : table) std::fprintf(stderr, " %08x", word);
                std::fprintf(stderr, "\n[C116d] capture complete bytes=%zu\n", sizeof(table));
                std::fflush(stderr);
            }
        }
    }
'''
nl = b"\r\n" if b"\r\n" in original else b"\n"
needle, hook = (part.replace(b"\n", nl) for part in (needle, hook))
assert original.count(needle) == 1
instrumented = b"#include <windows.h>" + nl + original.replace(needle, hook + needle)
if sys.argv[1] == "apply":
    assert source.read_bytes() == original
    if not backup.exists():
        backup.write_bytes(original)
    source.write_bytes(instrumented)
elif sys.argv[1] == "restore":
    assert backup.exists() and source.read_bytes() == instrumented
    source.write_bytes(original)
