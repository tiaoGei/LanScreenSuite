#pragma once
#include <cstdint>

constexpr uint32_t PACKET_MAGIC = 0x4C414E53; // "LANS"
constexpr uint32_t MAX_PACKET_SIZE = 32 * 1024 * 1024; // 单包上限 32MB
constexpr uint16_t DEFAULT_STREAM_PORT = 29500;

enum class PacketType : uint8_t {
    HEARTBEAT     = 0x01, // 心跳
    VIDEO_CONFIG  = 0x10, // 视频流配置（预留）
    VIDEO_FRAME   = 0x11, // 视频帧（预留）
    FILE_OFFER    = 0x20, // LocalSend 文件请求（预留）
    FILE_ACCEPT   = 0x21, // 文件接收确认（预留）
    FILE_CHUNK    = 0x22, // 文件分片（预留）
    CTRL_LOCK     = 0x30, // 极域锁屏/置顶（预留）
    CTRL_INPUT    = 0x31, // 远程输入控制（预留）
    CTRL_MSG      = 0x32  // 屏幕消息（预留）
};

enum VideoFlags : uint8_t {
    FLAG_NONE      = 0x00,
    FLAG_KEY_FRAME = 0x01
};

#pragma pack(push, 1)
struct PacketHeader {
    uint32_t   magic;
    PacketType type;
    uint8_t    flags;
    uint16_t   reserved;
    uint32_t   payloadLen;
    uint64_t   timestamp;
};
#pragma pack(pop)

static_assert(sizeof(PacketHeader) == 20, "PacketHeader must be 20 bytes");