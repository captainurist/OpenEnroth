#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>

#ifdef __linux__
#include <sys/resource.h>
#endif

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/InputStream.h"
#include "Utility/Streams/MemoryInputStream.h"
#include "Utility/Streams/OutputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"
#include "Utility/Streams/Tests/UnsizedInputStream.h"
#include "Utility/System/Fs.h"
// ======== InputStream
// Ported from PR #2556 (origin/raw-file-io be55699603b) onto master 93a5f37f8db. Paste into
// src/Utility/Streams/Tests/InputStream_ut.cpp.
//
// Includes to add: "Utility/Exception.h". The file already has InPlaceTests.h and UnsizedInputStream.h.
//
// Helpers go after the includes. LyingInputStream is the same class as ShrinkingInputStream on origin/filehandle-wip,
// keep only one of them.
//
// Expected on master: PositionAfterThrowingUnderflow, ReadAllReadsPastReportedSize, ReadAllPastReportedSize and
// ReadAllClearsOnThrow fail. ReadUntilDelimiterNotFound and SizeUnknownByDefault pass.

// ---- helpers ----

class LyingInputStream : public UnsizedInputStream {
    // Reports a size other than what it holds, like a file that changed after it was opened, or a procfs file whose
    // st_size is 0.
 public:
    LyingInputStream(const void *data, size_t size, size_t reportedSize) : UnsizedInputStream(data, size) {
        open({}, reportedSize, {});
    }
};

class ThrowingInputStream : public InputStream {
    // Hands out the data it was opened with, then fails every refill after pointing the buffer at unrelated memory.
 public:
    ThrowingInputStream(const void *data, size_t size, size_t reportedSize) {
        const char *start = static_cast<const char *>(data);
        open(Buffer(start, start, start + size), reportedSize, {});
    }

 protected:
    virtual size_t _underflow(void *, size_t, Buffer *buffer) override {
        buffer->reset(_scratch, _scratch + 7, _scratch + sizeof(_scratch));
        throw Exception("underflow failed");
    }

 private:
    char _scratch[64] = {};
};

// ---- new tests ----

UNIT_TEST(P2556InputStream, PositionAfterThrowingUnderflow) {
    // A refill that throws after replacing the buffer should leave position() counting exactly the bytes handed out.
    std::string data = "hello";

    ThrowingInputStream in(data.data(), data.size(), data.size());
    char buf[10];
    EXPECT_THROW((void) in.read(buf, sizeof(buf)), Exception);
    EXPECT_EQ(in.position(), 5u); // The buffered bytes went into buf before the refill threw.

    ThrowingInputStream in2(data.data(), data.size(), data.size());
    EXPECT_THROW((void) in2.readUntil('\0'), Exception);
    EXPECT_EQ(in2.position(), 5u);
}

UNIT_TEST(P2556InputStream, ReadAllReadsPastReportedSize) {
    // readAll should read everything the stream holds, treating the reported size as a hint, also when it's 0.
    std::string data = inPlaceTestData(100);

    LyingInputStream in(data.data(), data.size(), 10);
    EXPECT_EQ(in.readAll(), data);

    LyingInputStream zeroSized(data.data(), data.size(), 0);
    EXPECT_EQ(zeroSized.readAll(), data);
}

UNIT_TEST(P2556InputStream, ReadAllPastReportedSize) {
    // readAll should return the rest of the stream when position() is already past size().
    std::string data = inPlaceTestData(100);
    LyingInputStream in(data.data(), data.size(), 5);

    char buf[50];
    EXPECT_EQ(in.read(buf, sizeof(buf)), 50u);
    ASSERT_GT(in.position(), in.size());
    EXPECT_EQ(in.readAll(), data.substr(50));
}

UNIT_TEST(P2556InputStream, ReadAllClearsOnThrow) {
    // readAll that throws should leave the destination empty, not holding the uninitialized tail it was sized to.
    std::string data = "hello";
    ThrowingInputStream in(data.data(), data.size(), 100);

    std::string dst;
    EXPECT_THROW((void) in.readAll(&dst), Exception);
    EXPECT_TRUE(dst.empty());
    EXPECT_THROW((void) in.readAll(), Exception);
}

// ---- replacement bodies for existing tests ----

// Replaces master's ReadUntilDelimiterNotFound. The second readUntil and position check are what #2556's
// PositionAfterReadUntilAtEnd adds over it.
UNIT_TEST(P2556InputStream, ReadUntilDelimiterNotFound) {
    MemoryInputStream input("hello", 5);
    std::string result = input.readUntil('\0');
    EXPECT_EQ(result, "hello");
    EXPECT_EQ(input.position(), 5u);

    EXPECT_EQ(input.readUntil('\0'), ""); // At the end of the stream already.
    EXPECT_EQ(input.position(), 5u);
}

// Replaces master's SizeUnknownByDefault, which checks size() == 0 on a MemoryInputStream and never sees the default.
UNIT_TEST(P2556InputStream, SizeUnknownByDefault) {
    UnsizedInputStream input("", 0);
    EXPECT_EQ(input.size(), static_cast<size_t>(-1));
}

// ======== OutputStream
// Ported from PR #2556 (origin/raw-file-io be55699603b) onto master 93a5f37f8db. Master has no OutputStream_ut.cpp,
// so this is a whole new file. Add `Streams/Tests/OutputStream_ut.cpp` to TEST_UTILITY_SOURCES in
// src/Utility/CMakeLists.txt, after `Streams/Tests/InputStream_ut.cpp`. Drop this header comment when pasting.
//
// Expected on master: both tests fail. position() comes out 7, the `used()` of the buffer the failing call left.
//
// Not ported: OutputStream.PositionAfterPartialOverflow. It needs #2556's `size_t *bytesAccepted` out parameter on
// `_overflow`. Master's `_overflow` has no way to report data that went straight to the target before a throw.









class ThrowingOutputStream : public OutputStream {
    // Takes writes that fit into its scratch buffer. Fails a bigger write, and every flush, after pointing the buffer
    // at unrelated memory.
 public:
    ThrowingOutputStream() {
        open({}, {});
    }

    virtual ~ThrowingOutputStream() {
        destroy();
    }

 protected:
    virtual void _overflow(Buffer *buffer, const void *data, size_t size) override {
        if (size > sizeof(_scratch)) {
            buffer->reset(_scratch, _scratch + 7, _scratch + sizeof(_scratch));
            throw Exception("overflow failed");
        }
        buffer->reset(_scratch, _scratch, _scratch + sizeof(_scratch));
        buffer->write(data, size);
    }

    virtual void _flush(Buffer *buffer) override {
        buffer->reset(_scratch, _scratch + 7, _scratch + sizeof(_scratch));
        throw Exception("flush failed");
    }

    virtual void _close(Buffer *buffer, bool canThrow) override {
        OutputStream::_close(buffer, canThrow);
    }

 private:
    char _scratch[64] = {};
};

UNIT_TEST(P2556OutputStream, PositionAfterThrowingOverflow) {
    // A write that throws without taking any data should leave position() where it was.
    ThrowingOutputStream out;
    EXPECT_THROW(out.write(std::string(100, 'a')), Exception);
    EXPECT_EQ(out.position(), 0u);
    out.close();
}

UNIT_TEST(P2556OutputStream, PositionAfterThrowingFlush) {
    // A flush that throws should leave position() where it was.
    ThrowingOutputStream out;
    out.write("hello");
    EXPECT_EQ(out.position(), 5u);
    EXPECT_THROW(out.flush(), Exception);
    EXPECT_EQ(out.position(), 5u);
    out.close();
}

// ======== FileInputStream
// Ported from PR #2556 (origin/raw-file-io be55699603b) onto master 93a5f37f8db. Paste into
// src/Utility/Streams/Tests/FileInputStream_ut.cpp. The file already includes InPlaceTests.h for inPlaceTestData().
// Add "Utility/Exception.h" for the last section.
//
// Expected on master: ReadAllAfterFileGrows, LargeSkipAfterFileGrows and SkipAgreesWithReadOnSeekOpaqueFiles fail.
// The four replacement bodies pass. The FileApi section passes, ReadAllOnProcfs fails.
//
// Not ported, master already has an equivalent: FileInputStream.ReopenWithoutClose is master's ReopenWhileOpen.

// ---- new tests ----

UNIT_TEST(P2556FileInputStream, ReadAllAfterFileGrows) {
    // readAll should also return what was written into the file after the stream was opened.
    Path tmpfile = Path("tmp_grow_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = inPlaceTestData(100);
    FileOutputStream(tmpfile).write(data.substr(0, 10));

    FileInputStream in(tmpfile);
    FileOutputStream(tmpfile).write(data); // Grows from 10 to 100 bytes while `in` is open.
    EXPECT_EQ(in.readAll(), data);
}

UNIT_TEST(P2556FileInputStream, LargeSkipAfterFileGrows) {
    // A skip through the seek path should go by the file as it is now, not by its size when the stream was opened.
    Path tmpfile = Path("tmp_skipgrow_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = inPlaceTestData(100);
    FileOutputStream(tmpfile).write(data.substr(0, 10));

    FileInputStream in(tmpfile, 4);
    FileOutputStream(tmpfile).write(data); // Grows from 10 to 100 bytes while `in` is open.
    EXPECT_EQ(in.skip(50), 50u);
    EXPECT_EQ(in.position(), 50u);
    EXPECT_EQ(in.readAll(), data.substr(50));
}

#ifdef __linux__
UNIT_TEST(P2556FileInputStream, SkipAgreesWithReadOnSeekOpaqueFiles) {
    // skip should consume what read would on a file whose end can't be found by seeking.
    FileInputStream in(Path("/dev/zero"), 8); // Seeking to the end of /dev/zero says 0.
    EXPECT_EQ(in.skip(100), 100u);
    EXPECT_EQ(in.position(), 100u);

    char buf[10] = {};
    EXPECT_EQ(in.read(buf, sizeof(buf)), 10u);
    EXPECT_EQ(std::string_view(buf, sizeof(buf)), std::string(sizeof(buf), '\0'));
    EXPECT_EQ(in.skip(100), 100u);
    EXPECT_EQ(in.position(), 210u);
}
#endif

// ---- replacement bodies for existing tests ----

UNIT_TEST(P2556FileInputStream, ReadUntil) {
    Path tmpfile = Path("tmp_readuntil_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    const char data[] = "hello\0world\0!";
    FileOutputStream(tmpfile).write(data, sizeof(data) - 1);

    FileInputStream in(tmpfile);
    EXPECT_EQ(in.readUntil('\0'), "hello");
    EXPECT_EQ(in.position(), 6u);
    EXPECT_EQ(in.readUntil('\0'), "world");
    EXPECT_EQ(in.position(), 12u);
    EXPECT_EQ(in.readAll(), "!");
    EXPECT_EQ(in.position(), 13u);
    in.close();
}

UNIT_TEST(P2556FileInputStream, LargeSkip) {
    Path tmpfile = Path("tmp_largeskip_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data = inPlaceTestData(2000);
    FileOutputStream(tmpfile).write(data);

    FileInputStream in(tmpfile, 128);

    // Small skip: goes through buffered fread.
    size_t skipped = in.skip(50);
    EXPECT_EQ(skipped, 50);

    // Large skip: drains the 78 buffered bytes, the other 222 exceed the buffer size and go through the seek path.
    skipped = in.skip(300);
    EXPECT_EQ(skipped, 300);

    std::string remaining = in.readAll();
    EXPECT_EQ(remaining, data.substr(350));
    in.close();
}

UNIT_TEST(P2556FileInputStream, ReadUntilMultiRefill) {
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
    EXPECT_EQ(in.position(), first.size() + 1);
    EXPECT_EQ(in.readAll(), second);
    EXPECT_EQ(in.position(), in.size());
    in.close();
}

UNIT_TEST(P2556FileInputStream, PositionAdvancesOnSkip) {
    Path tmpfile = Path("tmp_pos_skip_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    std::string data = inPlaceTestData(2000);
    FileOutputStream(tmpfile).write(data);

    // Use small buffer to test both buffered and seeked skips.
    FileInputStream in(tmpfile, 128);

    (void) in.skip(50);
    EXPECT_EQ(in.position(), 50u);

    (void) in.skip(300); // Drains the 78 buffered bytes, the other 222 go through the seek path.
    EXPECT_EQ(in.position(), 350u);

    EXPECT_EQ(in.readAll(), data.substr(350));
    EXPECT_EQ(in.position(), in.size());
    in.close();
}

// ---- real-OS-failure stand-ins for FileApi tests (optional) ----

#ifdef __linux__
UNIT_TEST(P2556FileInputStream, ReadErrorIsReported) {
    // A failing read should throw with the file's path, on both the buffered and the direct read path.
    FileInputStream in(Path("/proc/self/mem"), 16); // Reading at offset 0 fails with EIO, nothing is mapped there.
    char buf[8];
    EXPECT_THROW_MESSAGE((void) in.read(buf, sizeof(buf)), "/proc/self/mem");

    std::string large(1000, 'x');
    EXPECT_THROW_MESSAGE((void) in.read(large.data(), large.size()), "/proc/self/mem");
}

// Not a #2556 test. It's the real-file case of InputStream.ReadAllReadsPastReportedSize with a reported size of 0.
UNIT_TEST(P2556FileInputStream, ReadAllOnProcfs) {
    // readAll should return the contents of a procfs file, which reports a size of 0.
    EXPECT_TRUE(FileInputStream(Path("/proc/self/status")).readAll().starts_with("Name:"));
}
#endif

// ======== FileOutputStream
// Ported from PR #2556 (origin/raw-file-io be55699603b) onto master 93a5f37f8db. Paste into
// src/Utility/Streams/Tests/FileOutputStream_ut.cpp.
//
// None of #2556's own FileOutputStream tests need porting:
// - ReopenWithoutClose is master's ReopenWhileOpen.
// - OpenFailure is master's FailedReopen.
// - RepeatedOverflow is covered by master's WriteInPlace.
// - PositionSurvivesFailedFlush is origin/filehandle-wip's PositionSurvivesFailedWrite.
// - DestructorSwallowsWriteError is origin/filehandle-wip's FailedWriteInDestructorDoesNotThrow.
//
// What follows are stand-ins for FileApi_ut.cpp tests that use a real OS failure instead of the injection table.
// Includes to add: <csignal>, <cstdio>, <cstdlib>, <algorithm> and <sys/resource.h>, the last under __linux__.
//
// Expected on master: ReopenAfterFailedClose passes. The three RLIMIT_FSIZE tests fail. They fail on
// origin/filehandle-wip too: FileHandle::write drops the partial count, and `_failed` drops the unwritten tail.

// ---- helper, after the includes ----

#ifdef __linux__
static void limitFileSize(rlim_t limit) {
    // RLIM_INFINITY lifts the soft limit back up to the hard one.
    rlimit value = {};
    getrlimit(RLIMIT_FSIZE, &value);
    value.rlim_cur = std::min(limit, value.rlim_max);
    setrlimit(RLIMIT_FSIZE, &value);
}
#endif

// ---- tests ----

#ifdef __linux__ // /dev/full fails every write, RLIMIT_FSIZE makes a write stop short.
UNIT_TEST(P2556FileOutputStream, ReopenAfterFailedClose) {
    // A stream whose close has failed should open and write another file normally.
    Path tmpfile = Path("tmp_reopen_after_failed_close_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = inPlaceTestData(30);

    FileOutputStream out(Path("/dev/full"));
    out.write("garbage"); // Fits into the buffer, so the write fails only at the close.
    EXPECT_THROW(out.close(), Exception);
    out.open(tmpfile);
    out.write(data);
    out.close();

    EXPECT_EQ(FileInputStream(tmpfile).readAll(), data);
}

UNIT_TEST(P2556FileOutputStream, PositionAfterShortWrite) {
    // A write that only partly reaches the file should move position() by what did reach it.
    Path tmpfile = Path("tmp_short_write_test.txt");
    ScopedTestFileSlot tmp(tmpfile);

    EXPECT_EXIT({
        signal(SIGXFSZ, SIG_IGN); // Otherwise writing past the limit kills the process.
        FileOutputStream out(tmpfile, 16);
        limitFileSize(40);
        try {
            out.write(inPlaceTestData(100)); // Bigger than the buffer, so it goes to the file directly.
        } catch (const Exception &) {
        }
        fprintf(stderr, "position %zu\n", out.position());
        std::_Exit(0);
    }, testing::ExitedWithCode(0), testing::HasSubstr("position 40\n"));
}

UNIT_TEST(P2556FileOutputStream, WriteResumesAfterShortWrite) {
    // Writing the data again from position() after a short write should leave the file holding the data once.
    Path tmpfile = Path("tmp_write_resume_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = inPlaceTestData(100);

    EXPECT_EXIT({
        signal(SIGXFSZ, SIG_IGN);
        FileOutputStream out(tmpfile, 16);
        limitFileSize(40);
        try {
            out.write(data);
        } catch (const Exception &) {
        }
        limitFileSize(RLIM_INFINITY);
        out.write(data.substr(out.position()));
        out.close();
        std::string written = FileInputStream(tmpfile).readAll();
        fprintf(stderr, "%zu bytes, %s\n", written.size(), written == data ? "intact" : "corrupt");
        std::_Exit(0);
    }, testing::ExitedWithCode(0), testing::HasSubstr("100 bytes, intact\n"));
}

UNIT_TEST(P2556FileOutputStream, CloseDoesNotDuplicateAfterFailedFlush) {
    // Closing after a flush that only partly reached the file should write the rest of the buffer, and only the rest.
    Path tmpfile = Path("tmp_flush_resume_test.txt");
    ScopedTestFileSlot tmp(tmpfile);
    std::string data = inPlaceTestData(50);

    EXPECT_EXIT({
        signal(SIGXFSZ, SIG_IGN);
        FileOutputStream out(tmpfile, 64);
        out.write(data);
        limitFileSize(20);
        try {
            out.flush();
        } catch (const Exception &) {
        }
        size_t position = out.position();
        limitFileSize(RLIM_INFINITY);
        out.close();
        std::string written = FileInputStream(tmpfile).readAll();
        fprintf(stderr, "position %zu, %zu bytes, %s\n", position, written.size(), written == data ? "intact" : "corrupt");
        std::_Exit(0);
    }, testing::ExitedWithCode(0), testing::HasSubstr("position 50, 50 bytes, intact\n"));
}
#endif

// ======== BlobInputStream
// Ported from PR #2556 (origin/raw-file-io be55699603b) onto master 93a5f37f8db. Paste into
// src/Utility/Streams/Tests/BlobInputStream_ut.cpp, and add <memory> to its includes.
//
// Expected on master: fails, BlobInputStream has no `_close` override and keeps `_blob` until destroyed or reopened.

UNIT_TEST(P2556BlobInputStream, CloseReleasesBlob) {
    // Closing the stream should release its blob, which for Blob::fromFile holds a memory mapping.
    std::string data = "hello world";
    std::shared_ptr<void> state = std::make_shared<int>(0);
    std::weak_ptr<void> watch = state;

    BlobInputStream stream(Blob::custom(data.data(), data.size(), std::move(state)));
    EXPECT_FALSE(watch.expired());
    EXPECT_EQ(stream.readAll(), data);
    EXPECT_FALSE(watch.expired());

    stream.close();
    EXPECT_TRUE(watch.expired());
}

// ======== BlobOutputStream
// Ported from PR #2556 (origin/raw-file-io be55699603b) onto master 93a5f37f8db. Paste into
// src/Utility/Streams/Tests/BlobOutputStream_ut.cpp, and add <memory> to its includes.
//
// Expected on master: both pass. They cover BlobOutputStream::_flush's empty-stream branch and the virtual
// destructor, which no master test reaches.
//
// Not ported: BlobOutputStream.ReopenWithoutClose is master's ReopenWhileOpen.

UNIT_TEST(P2556BlobOutputStream, FlushWithoutWriting) {
    // Flushing a stream nothing was written into should hand the target an empty blob with the stream's display path.
    Blob blob = Blob::fromString("old");
    BlobOutputStream output(&blob, "empty.bin");
    output.flush();
    EXPECT_EQ(blob.size(), 0u);
    EXPECT_EQ(blob.displayPath(), "empty.bin");
    output.close();
}

UNIT_TEST(P2556BlobOutputStream, DeleteThroughBasePointer) {
    // Deleting the stream through an OutputStream pointer should write what it holds into the target blob.
    Blob blob;
    std::unique_ptr<OutputStream> output = std::make_unique<BlobOutputStream>(&blob);
    output->write("hello");
    output.reset();
    EXPECT_EQ(blob.str(), "hello");
}
