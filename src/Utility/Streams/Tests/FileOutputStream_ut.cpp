#include <cstdlib>
#include <string>
#include <filesystem>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"
#include "Utility/System/Fs.h"

UNIT_TEST(FileOutputStream, Write) {
    Path tmpfile = Path("tmp_test.txt");
    const char *tmpfilecontent = "1234\n";
    size_t tmpfilesize = strlen(tmpfilecontent);

    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write(tmpfilecontent, tmpfilesize);
    out.close();

    FileInputStream in(tmpfile);

    char buf[1024] = {};
    size_t bytes = in.read(buf, 1024);;
    EXPECT_EQ(bytes, 5);
    EXPECT_EQ(strcmp(buf, tmpfilecontent), 0);

    bytes = in.read(buf, 1024);
    EXPECT_EQ(bytes, 0);
    in.close();
}

UNIT_TEST(FileOutputStream, FlushMidStream) {
    Path tmpfile = Path("tmp_flush_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.flush();

    {
        FileInputStream in(tmpfile);
        EXPECT_EQ(in.readAll(), "hello");
    }

    out.write(" world");
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "hello world");
}

UNIT_TEST(FileOutputStream, LargeWriteBypassesBuffer) {
    // Use a small buffer so that a large write goes through the direct-write path in _overflow.
    Path tmpfile = Path("tmp_largewrite_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile, 64);
    std::string large(1024, 'x');
    out.write(large.data(), large.size());
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), large);
}

UNIT_TEST(FileOutputStream, MixedSmallAndLargeWrites) {
    Path tmpfile = Path("tmp_mixed_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile, 64);

    std::string expected;

    out.write("hello");
    expected += "hello";

    std::string large(256, 'y');
    out.write(large.data(), large.size());
    expected += large;

    out.write(" end");
    expected += " end";

    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), expected);
}

UNIT_TEST(FileOutputStream, CloseIdempotent) {
    Path tmpfile = Path("tmp_closeidem_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.close();
    EXPECT_FALSE(out.isOpen());
    EXPECT_NO_THROW(out.close()); // Double close is fine.
    EXPECT_FALSE(out.isOpen());
}

UNIT_TEST(FileOutputStream, ReopenAfterClose) {
    Path tmpfile = Path("tmp_reopen_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("first");
    out.close();

    out.open(tmpfile);
    out.write("second");
    out.close();

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "second"); // File is overwritten, not appended.
}

UNIT_TEST(FileOutputStream, ReopenWhileOpen) {
    // Reopening an open stream should flush the first file, and write the second one with the new buffer size.
    Path tmpfile1 = Path("tmp_reopen_open1_test.txt");
    Path tmpfile2 = Path("tmp_reopen_open2_test.txt");
    ScopedTestFileSlot tmp1(tmpfile1);
    ScopedTestFileSlot tmp2(tmpfile2);
    std::string data(100, 'x');

    FileOutputStream out(tmpfile1, 4);
    out.write("abc"); // Fits into the buffer, so nothing reaches the file before the reopen.
    out.open(tmpfile2, 1024);
    out.write(data);
    out.close();

    EXPECT_EQ(FileInputStream(tmpfile1).readAll(), "abc");
    EXPECT_EQ(FileInputStream(tmpfile2).readAll(), data);
}

UNIT_TEST(FileOutputStream, FailedReopen) {
    // A reopen that fails should leave the stream closed.
    Path tmpfile = Path("tmp_failed_reopen_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream out(tmpfile);
    EXPECT_THROW_MESSAGE(out.open(Path("no_such_dir/tmp_failed_reopen_test.txt")), "no_such_dir");
    EXPECT_FALSE(out.isOpen());
}

#ifdef __linux__ // Only Linux has /dev/full, which fails every write.
UNIT_TEST(FileOutputStream, FailedClose) {
    // A close that fails should still close the stream.
    FileOutputStream out(Path("/dev/full"));
    out.write("abc"); // Fits into the buffer, so the write fails only at the close.
    EXPECT_THROW(out.close(), Exception);
    EXPECT_FALSE(out.isOpen());
}

UNIT_TEST(FileOutputStream, PositionAfterFailedWrite) {
    // A failed flush should leave the position where it was, and later writes should keep counting from there.
    FileOutputStream out(Path("/dev/full"), 64);
    out.write(std::string(63, 'a'));
    EXPECT_EQ(out.position(), 63u);
    EXPECT_THROW(out.flush(), Exception);
    EXPECT_EQ(out.position(), 63u);
    out.write("XYZ");
    EXPECT_EQ(out.position(), 66u);
    EXPECT_NO_THROW(out.close());
}

UNIT_TEST(FileOutputStream, FailedFlushNotRetriedOnClose) {
    // A buffer that failed to flush should not be written again by close.
    FileOutputStream out(Path("/dev/full"), 64);
    out.write("hello");
    EXPECT_THROW(out.flush(), Exception);
    EXPECT_NO_THROW(out.close());
}

UNIT_TEST(FileOutputStream, FailedLargeWriteNotRetried) {
    // A large write that failed should not be written again by close.
    FileOutputStream out(Path("/dev/full"), 64);
    EXPECT_THROW(out.write(std::string(200, 'a')), Exception);
    EXPECT_NO_THROW(out.close());
}

UNIT_TEST(FileOutputStream, FailedWriteInDestructor) {
    // A destructor that fails to write the buffer out should not throw.
    EXPECT_NO_THROW({
        FileOutputStream out(Path("/dev/full"), 64);
        out.write("hello");
    });
}
#endif

UNIT_TEST(FileOutputStream, WriteAcrossBuffers) {
    // Writes that straddle the buffer end, fill it exactly, or come in many small pieces should all land in order.
    Path tmpfile = Path("tmp_write_across_buffers_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string expected;
    FileOutputStream out(tmpfile, 64);
    for (size_t size : {50, 30, 64, 10, 64, 63, 1, 65}) {
        std::string chunk(size, static_cast<char>('a' + expected.size() % 26));
        out.write(chunk);
        expected += chunk;
    }
    for (int i = 0; i < 500; i++) {
        std::string chunk(7, static_cast<char>('a' + (i % 26)));
        out.write(chunk);
        expected += chunk;
    }
    EXPECT_EQ(out.position(), expected.size());
    out.close();

    EXPECT_EQ(FileInputStream(tmpfile).readAll(), expected);
}

UNIT_TEST(FileOutputStream, TruncatesExistingFile) {
    // Opening an existing file should truncate it.
    Path tmpfile = Path("tmp_truncate_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).write(std::string(100, 'x'));
    EXPECT_EQ(fs::stat(tmpfile).size, 100);

    FileOutputStream(tmpfile).write("ab");
    EXPECT_EQ(fs::stat(tmpfile).size, 2);
}

UNIT_TEST(FileOutputStream, CreatesEmptyFile) {
    // Opening a file for writing should create it even if nothing gets written.
    Path tmpfile = Path("tmp_creates_empty_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream out(tmpfile);
    EXPECT_EQ(fs::stat(tmpfile), FileStat(FILE_REGULAR, 0));
}

UNIT_TEST(FileOutputStream, FlushWritesEverything) {
    // After a flush the file should hold exactly what was written, and a second flush should change nothing.
    Path tmpfile = Path("tmp_flush_everything_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile, 64);
    out.write(std::string(200, 'a'));
    out.flush();
    EXPECT_EQ(fs::stat(tmpfile).size, 200);
    out.write(std::string(10, 'b'));
    out.flush();
    out.flush();
    EXPECT_EQ(fs::stat(tmpfile).size, 210);
    out.close();

    EXPECT_EQ(FileInputStream(tmpfile).readAll(), std::string(200, 'a') + std::string(10, 'b'));
}

UNIT_TEST(FileOutputStream, DestructorFlushesAfterLargeWrite) {
    // The destructor should write out what's buffered after a write that went past the buffer.
    Path tmpfile = Path("tmp_dtor_large_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string large(500, 'x');
    std::string tail(10, 'y');
    {
        FileOutputStream out(tmpfile, 64);
        out.write(large);
        out.write(tail);
    }

    EXPECT_EQ(FileInputStream(tmpfile).readAll(), large + tail);
}

UNIT_TEST(FileOutputStream, UnicodePath) {
    // A file with a non-ASCII name should be created under that name.
    std::u8string u8path = u8"файл_output.txt";
    Path tmpfile = Path(reinterpret_cast<const char *>(u8path.c_str()));
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream(tmpfile).write(std::string(300, 'w'));

    EXPECT_TRUE(std::filesystem::exists(u8path));
    EXPECT_EQ(std::filesystem::file_size(u8path), 300u);
}

UNIT_TEST(FileOutputStream, PositionStartsAtZero) {
    Path tmpfile = Path("tmp_pos_start_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    EXPECT_EQ(out.position(), 0u);
    out.close();
}

UNIT_TEST(FileOutputStream, PositionAdvancesOnWrite) {
    Path tmpfile = Path("tmp_pos_write_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    EXPECT_EQ(out.position(), 5u);
    out.write(" world");
    EXPECT_EQ(out.position(), 11u);
    out.close();
}

UNIT_TEST(FileOutputStream, PositionAfterFlush) {
    Path tmpfile = Path("tmp_pos_flush_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    out.flush();
    EXPECT_EQ(out.position(), 5u);
    out.write(" world");
    EXPECT_EQ(out.position(), 11u);
    out.close();
}

UNIT_TEST(FileOutputStream, PositionAfterLargeWrite) {
    Path tmpfile = Path("tmp_pos_large_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile, 64);
    std::string large(1024, 'x');
    out.write(large);
    EXPECT_EQ(out.position(), 1024u);
    out.close();
}

UNIT_TEST(FileOutputStream, DestructorFlushesBuffer) {
    Path tmpfile = Path("tmp_dtor_flush_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    {
        FileOutputStream out(tmpfile);
        out.write("hello");
        // No explicit close() - destructor should flush.
    }

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readAll(), "hello");
}

UNIT_TEST(FileOutputStream, PositionResetsOnReopen) {
    Path tmpfile = Path("tmp_pos_reopen_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    FileOutputStream out(tmpfile);
    out.write("hello");
    EXPECT_EQ(out.position(), 5u);
    out.close();

    out.open(tmpfile);
    EXPECT_EQ(out.position(), 0u);
    out.close();
}

UNIT_TEST(FileOutputStream, WriteInPlace) {
    // writeInPlace mixed with plain writes should write the data into the file unchanged.
    std::string data = inPlaceTestData(10000);
    Path tmpfile = Path("tmp_writeinplace_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    FileOutputStream output(tmpfile, 64);
    testInPlaceMixed(&output, data, [&] { return FileInputStream(tmpfile).readAll(); });
}
