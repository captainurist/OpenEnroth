#include <cstdlib>
#include <string>
#include <filesystem>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"
#include "Utility/System/Fs.h"

UNIT_TEST(FileInputStream, Skip) {
    Path tmpfile = Path("tmp_test.txt");
    std::string data(3000, 'a');

    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write(data.data(), data.size());

    FileInputStream in(tmpfile);
    size_t bytes = in.skip(50);
    EXPECT_EQ(bytes, 50);

    bytes = in.skip(2000);
    EXPECT_EQ(bytes, 2000);

    char buf[1024] = {};
    bytes = in.read(buf, 1024);
    EXPECT_EQ(bytes, 950);
    EXPECT_EQ(std::string_view(buf, 950), std::string(950, 'a'));
    in.close();
}

UNIT_TEST(FileInputStream, ExceptionMessages) {
    const char *fileName = "afjhrbluxnkskghelxrigjmgdhckeog.txt";

    EXPECT_FALSE(fs::exists(fileName));
    EXPECT_THROW_MESSAGE(FileInputStream in(fileName), fileName);
}

UNIT_TEST(FileInputStream, ReadUntil) {
    Path tmpfile = Path("tmp_readuntil_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    const char data[] = "hello\0world\0!";
    FileOutputStream(tmpfile).write(data, sizeof(data) - 1);

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readUntil('\0'), "hello");
    EXPECT_EQ(in.readUntil('\0'), "world");
    EXPECT_EQ(in.readAll(), "!");
    in.close();
}

UNIT_TEST(FileInputStream, ReadUntilLargeData) {
    Path tmpfile = Path("tmp_readuntil_large_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string first(10000, 'a');
    std::string second(5000, 'b');

    FileOutputStream out(tmpfile);
    out.write(first.data(), first.size());
    char delim = '\0';
    out.write(&delim, 1);
    out.write(second.data(), second.size());
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readUntil('\0'), first);
    EXPECT_EQ(in.readAll(), second);
    in.close();
}

UNIT_TEST(FileInputStream, ReadSmallChunks) {
    Path tmpfile = Path("tmp_readchunks_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(20000, 'x');
    for (size_t i = 0; i < data.size(); i++)
        data[i] = static_cast<char>('a' + (i % 26));

    FileOutputStream(tmpfile).write(data.data(), data.size());

    FileInputStream in(tmpfile);
    std::string result;
    char buf[100];
    while (true) {
        size_t bytes = in.read(buf, sizeof(buf));
        if (bytes == 0) break;
        result.append(buf, bytes);
    }
    EXPECT_EQ(result, data);
    in.close();
}

UNIT_TEST(FileInputStream, ReadAllLargeFile) {
    Path tmpfile = Path("tmp_readall_large_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(50000, 'z');
    FileOutputStream(tmpfile).write(data.data(), data.size());

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), data);
    in.close();
}

UNIT_TEST(FileInputStream, SkipAndRead) {
    Path tmpfile = Path("tmp_skipread_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(20000, 'a');
    for (size_t i = 0; i < data.size(); i++)
        data[i] = static_cast<char>('a' + (i % 26));

    FileOutputStream(tmpfile).write(data.data(), data.size());

    FileInputStream in(tmpfile);

    size_t skipped = in.skip(50);
    EXPECT_EQ(skipped, 50);

    skipped = in.skip(15000);
    EXPECT_EQ(skipped, 15000);

    std::string remaining = in.readAll();
    EXPECT_EQ(remaining, data.substr(15050));
    in.close();
}

UNIT_TEST(FileInputStream, LargeSkip) {
    Path tmpfile = Path("tmp_largeskip_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(2000, 'a');
    for (size_t i = 0; i < data.size(); i++)
        data[i] = static_cast<char>('a' + (i % 26));

    FileOutputStream(tmpfile).write(data.data(), data.size());

    // Use a small buffer so that skip(200) exceeds buffer size and triggers the seek path.
    FileInputStream in(tmpfile, 128);

    // Small skip: goes through buffered fread.
    size_t skipped = in.skip(50);
    EXPECT_EQ(skipped, 50);

    // Large skip: exceeds buffer size, triggers fseeko.
    skipped = in.skip(200);
    EXPECT_EQ(skipped, 200);

    std::string remaining = in.readAll();
    EXPECT_EQ(remaining, data.substr(250));
    in.close();
}

UNIT_TEST(FileInputStream, LargeSkipPastEnd) {
    Path tmpfile = Path("tmp_largeskip_end_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello");

    FileInputStream in(tmpfile, 4);

    // Skip more than the file contains.
    size_t skipped = in.skip(1000);
    EXPECT_EQ(skipped, 5);

    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, CloseIdempotent) {
    Path tmpfile = Path("tmp_closeidem_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello");

    FileInputStream in(tmpfile);
    in.close();
    EXPECT_FALSE(in.isOpen());
    EXPECT_NO_THROW(in.close()); // Double close is fine.
    EXPECT_FALSE(in.isOpen());
}

UNIT_TEST(FileInputStream, ReopenAfterClose) {
    Path tmpfile1 = Path("tmp_reopen1_test.txt");
    Path tmpfile2 = Path("tmp_reopen2_test.txt");
    ScopedTestFileSlot tmp1(tmpfile1);
    ScopedTestFileSlot tmp2(tmpfile2);

    FileOutputStream(tmpfile1).write("first");
    FileOutputStream(tmpfile2).write("second");

    FileInputStream in(tmpfile1);
    EXPECT_EQ(in.readAll(), "first");
    in.close();

    in.open(tmpfile2);
    EXPECT_TRUE(in.isOpen());
    EXPECT_EQ(in.readAll(), "second");
    in.close();
}

UNIT_TEST(FileInputStream, ReopenWhileOpen) {
    // Reopening an open stream with a bigger buffer size should work.
    Path tmpfile = Path("tmp_reopen_bigger_buffer_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data(100000, 'x');
    FileOutputStream(tmpfile).write(data);

    FileInputStream in(tmpfile, 4);
    in.skipOrFail(1); // Small skip, so that the stream gets a buffer.
    in.open(tmpfile, 1024 * 1024);
    EXPECT_EQ(in.readAll(), data);
}

UNIT_TEST(FileInputStream, FailedReopen) {
    // A reopen that fails should leave the stream closed.
    Path tmpfile = Path("tmp_failed_reopen_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).write("x");

    FileInputStream in(tmpfile);
    EXPECT_THROW_MESSAGE(in.open(Path("no_such_dir/tmp_failed_reopen_test.txt")), "no_such_dir");
    EXPECT_FALSE(in.isOpen());
}

UNIT_TEST(FileInputStream, ReadUntilMultiRefill) {
    Path tmpfile = Path("tmp_readuntil_multirefill_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    // 500 bytes of 'a', then a '\0' delimiter, then 200 bytes of 'b'.
    // With a 64-byte buffer, readUntil needs ~8 refills to find the delimiter.
    std::string first(500, 'a');
    std::string second(200, 'b');

    FileOutputStream out(tmpfile);
    out.write(first.data(), first.size());
    char delim = '\0';
    out.write(&delim, 1);
    out.write(second.data(), second.size());
    out.close();

    FileInputStream in(tmpfile, 64);
    EXPECT_EQ(in.readUntil('\0'), first);
    EXPECT_EQ(in.readAll(), second);
    in.close();
}

UNIT_TEST(FileInputStream, ReadUntilNotFound) {
    Path tmpfile = Path("tmp_readuntil_notfound_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    // No delimiter in data — readUntil should return everything.
    std::string data(300, 'x');

    FileOutputStream(tmpfile).write(data.data(), data.size());

    FileInputStream in(tmpfile, 64);
    EXPECT_EQ(in.readUntil('\0'), data);
    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, ReadAllEmpty) {
    Path tmpfile = Path("tmp_readall_empty_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).close(); // Empty file.

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "");
    in.close();
}

UNIT_TEST(FileInputStream, SizeMatchesFileSize) {
    Path tmpfile = Path("tmp_size_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello world!");

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.size(), 12u);
    in.close();
}

UNIT_TEST(FileInputStream, PositionStartsAtZero) {
    Path tmpfile = Path("tmp_pos_start_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello");

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.position(), 0u);
    in.close();
}

UNIT_TEST(FileInputStream, PositionAdvancesOnRead) {
    Path tmpfile = Path("tmp_pos_read_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello world");

    FileInputStream in(tmpfile);
    char buf[5];
    in.readOrFail(buf, 5);
    EXPECT_EQ(in.position(), 5u);
    in.close();
}

UNIT_TEST(FileInputStream, PositionAdvancesOnSkip) {
    Path tmpfile = Path("tmp_pos_skip_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data(2000, 'x');
    FileOutputStream(tmpfile).write(data);

    // Use small buffer to test both buffered and seeked skips.
    FileInputStream in(tmpfile, 128);

    (void) in.skip(50);
    EXPECT_EQ(in.position(), 50u);

    (void) in.skip(200); // Large skip via seek.
    EXPECT_EQ(in.position(), 250u);

    EXPECT_EQ(in.readAll(), data.substr(250));
    EXPECT_EQ(in.position(), in.size());
    in.close();
}

UNIT_TEST(FileInputStream, PositionAfterReadAll) {
    Path tmpfile = Path("tmp_pos_readall_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream(tmpfile).write("hello");

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "hello");
    EXPECT_EQ(in.position(), 5u);
    EXPECT_EQ(in.position(), in.size());
    in.close();
}

UNIT_TEST(FileInputStream, PositionResetsOnReopen) {
    Path tmpfile1 = Path("tmp_pos_reopen1_test.txt");
    Path tmpfile2 = Path("tmp_pos_reopen2_test.txt");
    ScopedTestFileSlot tmp1(tmpfile1);
    ScopedTestFileSlot tmp2(tmpfile2);

    FileOutputStream out1(tmpfile1);
    out1.write("first");
    out1.close();

    FileOutputStream out2(tmpfile2);
    out2.write("second!");
    out2.close();

    FileInputStream in(tmpfile1);
    (void) in.skip(3);
    EXPECT_EQ(in.position(), 3u);
    in.close();

    in.open(tmpfile2);
    EXPECT_EQ(in.position(), 0u);
    EXPECT_EQ(in.size(), 7u);
    in.close();
}

UNIT_TEST(FileInputStream, ReadInPlace) {
    // readInPlace should refill an empty file buffer, and hand out the whole file in order when mixed with plain reads.
    std::string data = inPlaceTestData(1000);
    Path tmpfile = Path("tmp_readinplace_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).write(data);

    FileInputStream input(tmpfile, 64);
    testInPlaceMixed(&input, data);
}

static std::string alphabetData(size_t size) {
    std::string result(size, '\0');
    for (size_t i = 0; i < size; i++)
        result[i] = static_cast<char>('a' + (i % 26));
    return result;
}

UNIT_TEST(FileInputStream, LargeSkipSeeks) {
    // A skip larger than the buffer should land where it says, with nothing buffered and after a buffered read.
    Path tmpfile = Path("tmp_large_skip_seeks_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetData(2000);
    FileOutputStream(tmpfile).write(data);

    FileInputStream in1(tmpfile, 128);
    EXPECT_EQ(in1.skip(500), 500u);
    EXPECT_EQ(in1.position(), 500u);
    EXPECT_EQ(in1.readAll(), data.substr(500));

    FileInputStream in2(tmpfile, 128);
    char buf[10];
    in2.readOrFail(buf, 10);
    EXPECT_EQ(in2.skip(500), 500u);
    EXPECT_EQ(in2.position(), 510u);
    EXPECT_EQ(in2.readAll(), data.substr(510));
}

UNIT_TEST(FileInputStream, ReadAtBufferSizeBoundary) {
    // Reads just under, at and just over the buffer size should all read the same bytes.
    Path tmpfile = Path("tmp_read_boundary_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = alphabetData(4096);
    FileOutputStream(tmpfile).write(data);

    for (size_t readSize : {1023, 1024, 1025}) {
        FileInputStream in(tmpfile, 1024);
        std::string buffer(readSize, '\0');
        EXPECT_EQ(in.read(buffer.data(), readSize), readSize);
        EXPECT_EQ(buffer, data.substr(0, readSize));
        EXPECT_EQ(in.position(), readSize);
        EXPECT_EQ(in.readAll(), data.substr(readSize));
    }
}

UNIT_TEST(FileInputStream, BinaryData) {
    // Every byte value should read back as written.
    Path tmpfile = Path("tmp_binary_test.bin");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data;
    for (int i = 0; i < 8; i++)
        for (int c = 0; c < 256; c++)
            data += static_cast<char>(c);
    data += "a\r\nb\x1A" "c";
    FileOutputStream(tmpfile).write(data);

    EXPECT_EQ(fs::stat(tmpfile).size, static_cast<int64_t>(data.size()));
    FileInputStream in(tmpfile);
    EXPECT_EQ(in.size(), data.size());
    EXPECT_EQ(in.readAll(), data);
}

UNIT_TEST(FileInputStream, EmptyFile) {
    // Every read and skip on an empty file should come back empty.
    Path tmpfile = Path("tmp_empty_file_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).close();

    FileInputStream in(tmpfile, 4);
    EXPECT_EQ(in.size(), 0u);
    EXPECT_EQ(in.skip(1000), 0u);
    char buf[10] = {};
    EXPECT_EQ(in.read(buf, sizeof(buf)), 0u);
    EXPECT_EQ(in.read(buf, sizeof(buf)), 0u);
    EXPECT_EQ(in.readUntil('\n'), "");
    EXPECT_EQ(in.position(), 0u);
}

UNIT_TEST(FileInputStream, TwoReaders) {
    // Two streams should be able to read the same file at once, and a reader should open a file that's being written.
    Path tmpfile = Path("tmp_two_readers_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello world");
    out.flush();

    FileInputStream in1(tmpfile);
    FileInputStream in2(tmpfile);
    EXPECT_EQ(in1.readAll(), "hello world");
    EXPECT_EQ(in2.readAll(), "hello world");
}

UNIT_TEST(FileInputStream, OpenDirectory) {
    // Opening a directory should fail.
    EXPECT_THROW(FileInputStream in(Path(".")), Exception);
}

UNIT_TEST(FileInputStream, UnicodePath) {
    // A file with a non-ASCII name should open, and a missing one should be named in the error.
    std::u8string u8path = u8"файл_input.txt";
    Path tmpfile = Path(reinterpret_cast<const char *>(u8path.c_str()));
    ScopedTestFileSlot tmp(tmpfile);
    std::string data(300, 'u');
    FileOutputStream(tmpfile).write(data);

    EXPECT_TRUE(std::filesystem::exists(u8path));
    FileInputStream in(tmpfile);
    EXPECT_EQ(in.size(), data.size());
    EXPECT_EQ(in.readAll(), data);

    std::u8string u8missing = u8"файл_missing_zzz.txt";
    const char *missing = reinterpret_cast<const char *>(u8missing.c_str());
    EXPECT_FALSE(fs::exists(missing));
    EXPECT_THROW_MESSAGE(FileInputStream in2(missing), missing);
}

#ifndef _WINDOWS
UNIT_TEST(FileInputStream, DevNull) {
    // /dev/null has no size, so the stream should be unsized, and it should read as empty.
    FileInputStream in(Path("/dev/null"));
    EXPECT_EQ(in.size(), static_cast<size_t>(-1));
    char buf[10] = {};
    EXPECT_EQ(in.read(buf, sizeof(buf)), 0u);
    EXPECT_EQ(in.readAll(), "");
    EXPECT_EQ(in.skip(1000), 0u);
    EXPECT_EQ(in.position(), 0u);
}

UNIT_TEST(FileInputStream, DevZero) {
    // /dev/zero has no size and never ends, so the stream should be unsized and skips should read through it.
    FileInputStream in(Path("/dev/zero"), 64);
    EXPECT_EQ(in.size(), static_cast<size_t>(-1));
    char buf[10] = {1};
    EXPECT_EQ(in.read(buf, sizeof(buf)), 10u);
    EXPECT_EQ(std::string_view(buf, 10), std::string(10, '\0'));
    EXPECT_EQ(in.skip(5000), 5000u);
    EXPECT_EQ(in.position(), 5010u);
}
#endif

