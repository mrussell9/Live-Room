#include "Archive.h"

#include <array>

namespace media
{
namespace
{
using juce::uint8;
using juce::uint32;
using juce::uint64;

constexpr int64 mostDirectoryBytes = 64ll << 20;   // (a Logic project's zip has a few thousand files: under 1 MB)
constexpr int mostEntries = 200000, pieceBytes = 1 << 16;

int u16 (const uint8* p)     { return (int) juce::ByteOrder::littleEndianShort (p); }
uint32 u32 (const uint8* p)  { return juce::ByteOrder::littleEndianInt (p); }
uint64 u64 (const uint8* p)  { return juce::ByteOrder::littleEndianInt64 (p); }

uint32 crcOf (uint32 crc, const uint8* data, int count)
{
    static const auto table = []
    {
        std::array<uint32, 256> t {};

        for (uint32 i = 0; i < 256; ++i)
        {
            auto c = i;

            for (int bit = 0; bit < 8; ++bit)
                c = (c & 1) != 0 ? 0xedb88320u ^ (c >> 1) : c >> 1;

            t[i] = c;
        }

        return t;
    }();

    crc = ~crc;

    for (int i = 0; i < count; ++i)
        crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);

    return ~crc;
}

/** Reads `count` bytes at `at`, or says no: never past the file's end. */
bool readAt (juce::FileInputStream& in, int64 at, void* into, int count)
{
    return at >= 0 && count >= 0 && at <= in.getTotalLength() - count && in.setPosition (at) && in.read (into, count) == count;
}

String nameFrom (const uint8* text, int length)
{
    const auto* chars = reinterpret_cast<const char*> (text);
    String name;

    if (juce::CharPointer_UTF8::isValidString (chars, length))
        name = String::fromUTF8 (chars, length);
    else   // (an old zip in another alphabet: each byte a letter; it will match nothing, and is reported missing)
        for (int i = 0; i < length && text[i] != 0; ++i)
            name << (juce::juce_wchar) text[i];

    return name.replaceCharacter ('\\', '/');
}

//==============================================================================
struct Zip final : Archive
{
    explicit Zip (const File& f) : file (f)
    {
        juce::FileInputStream in (file);

        if (! in.openedOk())
            fail ("badZip", "the zip cannot be opened");

        // The end record: 22 bytes and a comment of up to 65535, at the very end.
        const auto size = in.getTotalLength();
        const auto tailSize = (int) juce::jmin (size, (int64) (22 + 65535));
        juce::HeapBlock<uint8> tail ((size_t) juce::jmax (22, tailSize));
        int64 endAt = -1;

        if (tailSize >= 22 && readAt (in, size - tailSize, tail, tailSize))
            for (int i = tailSize - 22; i >= 0 && endAt < 0; --i)
                if (u32 (tail + i) == 0x06054b50 && i + 22 + u16 (tail + i + 20) <= tailSize)
                    endAt = i;

        if (endAt < 0)
            fail ("badZip", "no end of zip record");

        const auto* end = tail + endAt;
        auto count = (uint64) u16 (end + 10), directoryBytes = (uint64) u32 (end + 12), directoryAt = (uint64) u32 (end + 16);
        uint8 far[56];

        // zip64: a locator just before the end record says where the larger one is
        if (const auto locator = size - tailSize + endAt - 20;
            readAt (in, locator, far, 20) && u32 (far) == 0x07064b50)
        {
            const auto at = u64 (far + 8);

            if (at > (uint64) size || ! readAt (in, (int64) at, far, 56) || u32 (far) != 0x06064b50)
                fail ("badZip", "the zip64 end record is not where it should be");

            count = u64 (far + 32);
            directoryBytes = u64 (far + 40);
            directoryAt = u64 (far + 48);
        }

        if (count > (uint64) mostEntries || directoryBytes > (uint64) mostDirectoryBytes || directoryAt > (uint64) size)
            fail ("badZip", "the zip's directory is not of a sensible size");

        juce::HeapBlock<uint8> directory ((size_t) directoryBytes + 1);

        if (! readAt (in, (int64) directoryAt, directory, (int) directoryBytes))
            fail ("badZip", "the zip's directory is cut short");

        int64 pos = 0;
        const auto all = (int64) directoryBytes;

        for (uint64 i = 0; i < count; ++i)
        {
            if (all - pos < 46 || u32 (directory + pos) != 0x02014b50)
                fail ("badZip", "the zip's directory is damaged");

            const auto* p = directory + pos;
            const auto nameBytes = u16 (p + 28), extraBytes = u16 (p + 30), commentBytes = u16 (p + 32);

            if (all - pos - 46 < nameBytes + extraBytes + commentBytes)
                fail ("badZip", "the zip's directory is damaged");

            Entry e;
            e.path = nameFrom (p + 46, nameBytes);
            e.locked = (u16 (p + 8) & 1) != 0;
            e.method = u16 (p + 10);
            const auto time = u16 (p + 12), date = u16 (p + 14);
            e.modified = juce::Time (1980 + (date >> 9), juce::jlimit (0, 11, ((date >> 5) & 15) - 1), juce::jlimit (1, 31, date & 31),
                                     juce::jmin (23, time >> 11), juce::jmin (59, (time >> 5) & 63), juce::jmin (59, (time & 31) * 2));
            e.crc = u32 (p + 16);
            auto packed = (uint64) u32 (p + 20), bytes = (uint64) u32 (p + 24), header = (uint64) u32 (p + 42);

            // zip64: the numbers that did not fit, in this order, in the extra field numbered 1
            for (int x = 0; x + 4 <= extraBytes;)
            {
                const auto* extra = p + 46 + nameBytes + x;
                const auto length = u16 (extra + 2);

                if (x + 4 + length > extraBytes)
                    break;

                if (u16 (extra) == 1)
                {
                    int at = 0;

                    for (auto* number : { &bytes, &packed, &header })
                        if (*number == 0xffffffffu && at + 8 <= length)
                        {
                            *number = u64 (extra + 4 + at);
                            at += 8;
                        }
                }

                x += 4 + length;
            }

            const auto isLink = (p[5] == 3) && ((u32 (p + 38) >> 28) & 0xf) == 0xa;   // (made on Unix: its file kind in the top bits)
            pos += 46 + nameBytes + extraBytes + commentBytes;

            if (e.path.isEmpty() || e.path.endsWithChar ('/') || isLink)
                continue;

            if (packed > (uint64) size || header > (uint64) size || bytes > (uint64) 1 << 46)
                fail ("badZip", "the zip's directory names a file that cannot be in it");

            e.packedBytes = (int64) packed;
            e.bytes = (int64) bytes;
            e.header = (int64) header;
            entries.push_back (std::move (e));
        }
    }

    void read (const Entry& e, const std::function<void (const void*, int)>& piece) const override
    {
        if (e.locked)
            fail ("locked", "the zip has a password");

        auto in = std::make_unique<juce::FileInputStream> (file);
        uint8 local[30];

        if (! in->openedOk() || ! readAt (*in, e.header, local, 30) || u32 (local) != 0x04034b50 || (e.method != 0 && e.method != 8))
            fail ("damaged", "a file in the zip is not where it should be, or is packed in a way not known here");

        const auto from = e.header + 30 + u16 (local + 26) + u16 (local + 28);

        if (from > in->getTotalLength() - e.packedBytes || (e.method == 0 && e.packedBytes != e.bytes))
            fail ("damaged", "a file in the zip is cut short");

        std::unique_ptr<juce::InputStream> stream = std::make_unique<juce::SubregionStream> (in.release(), from, e.packedBytes, true);

        if (e.method == 8)
            stream = std::make_unique<juce::GZIPDecompressorInputStream> (stream.release(), true, juce::GZIPDecompressorInputStream::deflateFormat, e.bytes);

        // Never more than it said it holds (a zip can unpack to a thousand times its size), and never less.
        juce::HeapBlock<uint8> block (pieceBytes);
        uint32 crc = 0;

        for (int64 done = 0; done < e.bytes;)
        {
            const auto got = stream->read (block, (int) juce::jmin ((int64) pieceBytes, e.bytes - done));

            if (got <= 0)
                fail ("damaged", "a file in the zip is cut short");

            crc = crcOf (crc, block, got);
            piece (block, got);
            done += got;
        }

        if (crc != e.crc || (e.bytes > 0 && stream->read (block, 1) > 0))
            fail ("damaged", "a file in the zip is not what its own check says");
    }

    File file;
};

//==============================================================================
struct Folder final : Archive
{
    Folder (const File& folder, const File& beside)
    {
        for (auto& root : { folder, beside })
            if (root != File() && root.isDirectory() && ! root.isSymbolicLink())
                for (const auto& found : juce::RangedDirectoryIterator (root, true, "*", File::findFiles, File::FollowSymlinks::no))
                {
                    if (found.getFile().isSymbolicLink())
                        continue;

                    if ((int) entries.size() >= mostEntries)
                        fail ("damaged", "too many files");

                    Entry e;
                    e.onDisk = found.getFile();
                    e.path = root.getFileName() + "/" + e.onDisk.getRelativePathFrom (root).replaceCharacter ('\\', '/');
                    e.bytes = found.getFileSize();
                    e.modified = found.getModificationTime();
                    entries.push_back (std::move (e));
                }
    }

    void read (const Entry& e, const std::function<void (const void*, int)>& piece) const override
    {
        juce::FileInputStream in (e.onDisk);
        juce::HeapBlock<uint8> block (pieceBytes);

        if (! in.openedOk())
            fail ("damaged", "a file of the project cannot be read");

        for (int64 done = 0; done < e.bytes;)
        {
            const auto got = in.read (block, (int) juce::jmin ((int64) pieceBytes, e.bytes - done));

            if (got <= 0)
                fail ("damaged", "a file of the project cannot be read");

            piece (block, got);
            done += got;
        }
    }
};
}

std::unique_ptr<Archive> openZip (const File& file)                              { return std::make_unique<Zip> (file); }
std::unique_ptr<Archive> openFolder (const File& folder, const File& beside)     { return std::make_unique<Folder> (folder, beside); }

juce::MemoryBlock readWhole (const Archive& archive, const Archive::Entry& e, int64 most)
{
    if (e.bytes > most)
        fail ("damaged", "a file of the project is larger than any such file is");

    // (grown as it comes, not set aside from what the file says of itself)
    juce::MemoryOutputStream out;
    archive.read (e, [&] (const void* data, int count) { out.write (data, (size_t) count); });
    return out.getMemoryBlock();
}
}
