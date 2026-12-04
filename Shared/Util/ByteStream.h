//=============================================================================
// ByteStream.h
// 通信データを「バイト列」に書き込む / 読み出すクラス
//
// ★構造体をそのまま memcpy して送らない理由
//   ・Windows(MSVC) と Linux(GCC) で型のサイズや詰め方が違うことがある
//   ・1項目ずつ「サイズの決まった型」で、決まった順番(リトルエンディアン)で
//     書けば、どのOS・コンパイラでも同じバイト列になる
//=============================================================================
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class ByteWriter
{
public:
    void WriteU8(uint8_t v)   { buf_.push_back(v); }
    void WriteI8(int8_t v)    { WriteU8((uint8_t)v); }
    void WriteU16(uint16_t v) { WriteU8((uint8_t)(v & 0xFF)); WriteU8((uint8_t)(v >> 8)); }
    void WriteI16(int16_t v)  { WriteU16((uint16_t)v); }
    void WriteU32(uint32_t v)
    {
        for (int i = 0; i < 4; ++i) WriteU8((uint8_t)((v >> (i * 8)) & 0xFF));
    }
    void WriteI32(int32_t v)  { WriteU32((uint32_t)v); }
    void WriteBool(bool v)    { WriteU8(v ? 1 : 0); }

    // 文字列：[長さ 1byte][中身]（maxLen を超える分は切り捨て）
    void WriteString(const std::string& s, size_t maxLen)
    {
        const size_t n = s.size() < maxLen ? s.size() : maxLen;
        WriteU8((uint8_t)n);
        buf_.insert(buf_.end(), s.begin(), s.begin() + (std::ptrdiff_t)n);
    }

    const uint8_t* Data() const { return buf_.data(); }
    size_t         Size() const { return buf_.size(); }
    void           Clear()      { buf_.clear(); }

private:
    std::vector<uint8_t> buf_;
};

class ByteReader
{
public:
    ByteReader(const uint8_t* data, size_t size) : data_(data), size_(size) {}

    uint8_t ReadU8()
    {
        if (pos_ + 1 > size_) { ok_ = false; return 0; }
        return data_[pos_++];
    }
    int8_t   ReadI8()  { return (int8_t)ReadU8(); }
    uint16_t ReadU16() { uint16_t lo = ReadU8(); uint16_t hi = ReadU8(); return (uint16_t)(lo | (hi << 8)); }
    int16_t  ReadI16() { return (int16_t)ReadU16(); }
    uint32_t ReadU32()
    {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= (uint32_t)ReadU8() << (i * 8);
        return v;
    }
    int32_t  ReadI32()  { return (int32_t)ReadU32(); }
    bool     ReadBool() { return ReadU8() != 0; }

    std::string ReadString(size_t maxLen)
    {
        const size_t n = ReadU8();
        if (n > maxLen || pos_ + n > size_) { ok_ = false; return std::string(); }
        std::string s((const char*)data_ + pos_, n);
        pos_ += n;
        return s;
    }

    // 途中でデータが足りなくなったら false（壊れたパケットは捨てる）
    bool   Ok() const        { return ok_; }
    size_t Remaining() const { return size_ - pos_; }

private:
    const uint8_t* data_;
    size_t size_;
    size_t pos_ = 0;
    bool   ok_  = true;
};
