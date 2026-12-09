#include "watchdog.h"

#include "crc32.h"

namespace hud {

namespace {

constexpr uint32_t kMagic = 0x4C4F4F50;  // "LOOP"

uint32_t crc_of(const LoopMark &mark)
{
    const uint32_t fields[3] = {mark.magic, mark.stage, mark.since_ms};
    return crc32(reinterpret_cast<const uint8_t *>(fields), sizeof fields);
}

const char *stage_name(uint32_t stage)
{
    switch (static_cast<LoopStage>(stage)) {
    case LoopStage::Draw: return "draw";
    case LoopStage::Sleep: return "sleep";
    case LoopStage::Power: return "power";
    case LoopStage::Wait: return "wait";
    case LoopStage::Event: return "event";
    }
    return nullptr;
}

}  // namespace

void mark_stage(LoopMark &mark, LoopStage stage, int64_t now_ms)
{
    mark.magic = kMagic;
    mark.stage = static_cast<uint32_t>(stage);
    mark.since_ms = static_cast<uint32_t>(now_ms);
    mark.crc = crc_of(mark);
}

void clear_mark(LoopMark &mark)
{
    mark.magic = 0;
    mark.crc = 0;
}

std::string watchdog_line(const LoopMark &mark)
{
    const char *name = mark.magic == kMagic && mark.crc == crc_of(mark) ? stage_name(mark.stage) : nullptr;
    if (name == nullptr) return "watchdog: stage unknown";
    return std::string("watchdog: stuck in ") + name + " at " + std::to_string(mark.since_ms) + " ms";
}

std::string StackPeak::take(uint32_t used)
{
    if (used <= peak_) return "";
    peak_ = used;
    return "stack: main peak " + std::to_string(used) + " of " + std::to_string(size_) + " bytes";
}

}  // namespace hud
