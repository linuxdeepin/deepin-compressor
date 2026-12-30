// Copyright (C) 2019-2026 ~ 2026 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "calculatesizethread.h"
#include "ut_commonstub.h"

#include "gtest/src/stub.h"
#include <gtest/gtest.h>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

/*******************************函数打桩************************************/



/*******************************单元测试************************************/
// 测试CompressPage
class UT_CalculateSizeThread : public ::testing::Test
{
public:
    UT_CalculateSizeThread(): m_tester(nullptr) {}

public:
    virtual void SetUp()
    {
        QStringList m_files{ "a.txt", "b.txt", "c.txt" }; // 添加的源文件数据（首层）
        QString m_strArchiveFullPath("/a/b/c/");       // 压缩包全路径（首层）

        FileEntry a;
        QList<FileEntry> m_listAddEntry{a};  // 添加的entry数据
        CompressOptions m_stOptions;        // 压缩参数
        QList<FileEntry> m_listAllEntry;    // 所有文件数据

        m_tester = new CalculateSizeThread(m_files, m_strArchiveFullPath, m_listAddEntry, m_stOptions);
        m_tester->disconnect();
    }

    virtual void TearDown()
    {
        delete m_tester;
    }

protected:
    CalculateSizeThread *m_tester;
};

TEST_F(UT_CalculateSizeThread, initTest)
{

}

TEST_F(UT_CalculateSizeThread, test_set_thread_stop)
{
    m_tester->set_thread_stop(true);
    EXPECT_EQ(m_tester->m_thread_stop, true);
}

TEST_F(UT_CalculateSizeThread, test_setBatchMode)
{
    m_tester->setBatchMode(true);
    EXPECT_EQ(m_tester->m_bBatchMode, true);
}

TEST_F(UT_CalculateSizeThread, test_run_001)
{
    Stub stub;
    QElapsedTimerStub::stub_QElapsedTimer_start(stub);
    QElapsedTimerStub::stub_QElapsedTimer_elapsed(stub, 1);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    m_tester->run();
    EXPECT_EQ(m_tester->m_qTotalSize, 3);
    EXPECT_EQ(m_tester->m_thread_stop, false);
}

TEST_F(UT_CalculateSizeThread, test_run_002)
{
    Stub stub;
    QElapsedTimerStub::stub_QElapsedTimer_start(stub);
    QElapsedTimerStub::stub_QElapsedTimer_elapsed(stub, 1);
    QFileInfoStub::stub_QFileInfo_exists(stub, false);
    QFileInfoStub::stub_QFileInfo_isSymLink(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    m_tester->run();
    EXPECT_EQ(m_tester->m_thread_stop, true);
}

TEST_F(UT_CalculateSizeThread, test_run_003)
{
    Stub stub;
    QElapsedTimerStub::stub_QElapsedTimer_start(stub);
    QElapsedTimerStub::stub_QElapsedTimer_elapsed(stub, 1);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    QFileInfoStub::stub_QFileInfo_exists(stub, false);
    QFileInfoStub::stub_QFileInfo_isSymLink(stub, false);
    m_tester->m_thread_stop = false;
    m_tester->run();
    EXPECT_EQ(m_tester->m_thread_stop, true);
}

TEST_F(UT_CalculateSizeThread, test_run_004)
{
    Stub stub;
    QElapsedTimerStub::stub_QElapsedTimer_start(stub);
    QElapsedTimerStub::stub_QElapsedTimer_elapsed(stub, 1);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, false);
    m_tester->m_thread_stop = false;
    m_tester->run();
    EXPECT_EQ(m_tester->m_thread_stop, true);
}

TEST_F(UT_CalculateSizeThread, test_ConstructAddOptionsByThread_001)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    QFileInfoStub::stub_QFileInfo_fileName(stub, "1.txt");
    QFileInfoStub::stub_QFileInfo_filePath(stub, "/a/b/1.txt");
    QFileInfo fi1;
    QFileInfoList filist{fi1};
    QDirStub::stub_QDir_exists(stub, true);
    QDirStub::stub_QDir_entryInfoList(stub, filist);

    m_tester->ConstructAddOptionsByThread("/a/b/");
    EXPECT_EQ(m_tester->m_qTotalSize, 1);
    EXPECT_EQ(m_tester->m_thread_stop, false);
}

TEST_F(UT_CalculateSizeThread, test_ConstructAddOptionsByThread_002)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    QFileInfoStub::stub_QFileInfo_fileName(stub, "1.txt");
    QFileInfoStub::stub_QFileInfo_filePath(stub, "/a/b/1.txt");
    QFileInfoStub::stub_QFileInfo_exists(stub, false);
    QFileInfoStub::stub_QFileInfo_isSymLink(stub, true);
    m_tester->ConstructAddOptionsByThread("/a/b/");
    EXPECT_EQ(m_tester->m_thread_stop, false);
}

TEST_F(UT_CalculateSizeThread, test_ConstructAddOptionsByThread_003)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    QFileInfoStub::stub_QFileInfo_fileName(stub, "1.txt");
    QFileInfoStub::stub_QFileInfo_filePath(stub, "/a/b/1.txt");
    QFileInfoStub::stub_QFileInfo_exists(stub, false);
    QFileInfoStub::stub_QFileInfo_isSymLink(stub, false);
    m_tester->m_thread_stop = false;
    m_tester->ConstructAddOptionsByThread("/a/b/");
    EXPECT_EQ(m_tester->m_thread_stop, false);
}

TEST_F(UT_CalculateSizeThread, test_ConstructAddOptionsByThread_004)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    QFileInfoStub::stub_QFileInfo_fileName(stub, "1.txt");
    QFileInfoStub::stub_QFileInfo_filePath(stub, "/a/b/1.txt");
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, false);
    m_tester->m_thread_stop = false;
    m_tester->ConstructAddOptionsByThread("/a/b/");
    EXPECT_EQ(m_tester->m_thread_stop, false);
}

TEST_F(UT_CalculateSizeThread, test_run_skip_not_exists)
{
    Stub stub;
    QElapsedTimerStub::stub_QElapsedTimer_start(stub);
    QElapsedTimerStub::stub_QElapsedTimer_elapsed(stub, 1);
    QFileInfoStub::stub_QFileInfo_exists(stub, false);
    QFileInfoStub::stub_QFileInfo_isSymLink(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    m_tester->m_thread_stop = false;
    m_tester->setBatchMode(true);
    m_tester->run();
    EXPECT_EQ(m_tester->m_thread_stop, false);
    EXPECT_EQ(m_tester->m_listFailedItems.isEmpty(), false);
}

// Batch mode: file size should be recorded in m_mapItemSizes, not double-counted in m_qTotalSize
TEST_F(UT_CalculateSizeThread, test_run_batch_mode_mapItemSizes)
{
    Stub stub;
    QElapsedTimerStub::stub_QElapsedTimer_start(stub);
    QElapsedTimerStub::stub_QElapsedTimer_elapsed(stub, 1);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 100);
    QFileInfoStub::stub_QFileInfo_fileName(stub, "a.txt");
    QFileInfoStub::stub_QFileInfo_filePath(stub, "/a/b/a.txt");
    m_tester->m_thread_stop = false;
    m_tester->m_qTotalSize = 0;
    m_tester->setBatchMode(true);
    m_tester->run();
    // m_mapItemSizes should have the file recorded
    EXPECT_EQ(m_tester->m_mapItemSizes.isEmpty(), false);
    // m_qTotalSize should have file sizes added once per file (not double-counted)
    // The fixture has 3 files, each stubbed to size 100
    EXPECT_EQ(m_tester->m_qTotalSize, 300);
}

TEST_F(UT_CalculateSizeThread, test_run_skip_not_readable)
{
    Stub stub;
    QElapsedTimerStub::stub_QElapsedTimer_start(stub);
    QElapsedTimerStub::stub_QElapsedTimer_elapsed(stub, 1);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, false);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    m_tester->m_thread_stop = false;
    m_tester->setBatchMode(true);
    m_tester->run();
    EXPECT_EQ(m_tester->m_thread_stop, false);
    EXPECT_EQ(m_tester->m_listFailedItems.isEmpty(), false);
}

// Verify QMap<QString,qint64> metatype is registered for cross-thread queued connections
TEST_F(UT_CalculateSizeThread, test_metatype_registered_QMap)
{
    // qRegisterMetaType is called in the constructor (SetUp creates the object)
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    int typeId = QMetaType::type("QMap<QString,qint64>");
    EXPECT_NE(typeId, (int)QMetaType::UnknownType);
#else
    auto metaType = QMetaType::fromName("QMap<QString,qint64>");
    EXPECT_TRUE(metaType.isValid());
#endif
}

// Verify batch mode with non-existent non-symlink file records failed items with correct reasons (mutex-protected)
TEST_F(UT_CalculateSizeThread, test_run_batch_not_exists_non_symlink)
{
    Stub stub;
    QElapsedTimerStub::stub_QElapsedTimer_start(stub);
    QElapsedTimerStub::stub_QElapsedTimer_elapsed(stub, 1);
    QFileInfoStub::stub_QFileInfo_exists(stub, false);
    QFileInfoStub::stub_QFileInfo_isSymLink(stub, false);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    QFileInfoStub::stub_QFileInfo_size(stub, 1);
    QFileInfoStub::stub_QFileInfo_fileName(stub, "a.txt");
    m_tester->m_thread_stop = false;
    m_tester->setBatchMode(true);
    m_tester->run();
    EXPECT_EQ(m_tester->m_thread_stop, false);
    EXPECT_EQ(m_tester->m_listFailedItems.size(), 3);
    EXPECT_EQ(m_tester->m_listFailedReasons.size(), 3);
}

TEST_F(UT_CalculateSizeThread, test_run_batch_directory_single_traversal)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString rootPath = tempDir.path() + "/root";
    ASSERT_TRUE(QDir().mkpath(rootPath + "/sub"));
    QFile file1(rootPath + "/a.txt");
    ASSERT_TRUE(file1.open(QIODevice::WriteOnly));
    file1.write(QByteArray(10, 'a'));
    file1.close();
    QFile file2(rootPath + "/sub/b.txt");
    ASSERT_TRUE(file2.open(QIODevice::WriteOnly));
    file2.write(QByteArray(20, 'b'));
    file2.close();

    CalculateSizeThread thread(QStringList() << rootPath, QString(), QList<FileEntry>(), CompressOptions());
    thread.setBatchMode(true);
    thread.run();

    EXPECT_EQ(thread.m_qTotalSize, 30);
    EXPECT_EQ(thread.m_mapItemSizes.value(rootPath), 30);
    EXPECT_TRUE(thread.m_listFailedItems.isEmpty());
    EXPECT_TRUE(thread.m_listFailedReasons.isEmpty());
}

TEST_F(UT_CalculateSizeThread, test_run_batch_directory_broken_symlink_fails_top_item)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString rootPath = tempDir.path() + "/root";
    ASSERT_TRUE(QDir().mkpath(rootPath));
    const QString brokenLink = rootPath + "/broken";
    ASSERT_TRUE(QFile::link(rootPath + "/not_exists", brokenLink));

    CalculateSizeThread thread(QStringList() << rootPath, QString(), QList<FileEntry>(), CompressOptions());
    thread.setBatchMode(true);
    thread.run();

    EXPECT_FALSE(thread.m_mapItemSizes.contains(rootPath));
    EXPECT_TRUE(thread.m_mapItemSizes.isEmpty());
    EXPECT_EQ(thread.m_listFailedItems, QStringList() << rootPath);
    EXPECT_EQ(thread.m_listFailedReasons.size(), 1);
    EXPECT_FALSE(thread.m_listFailedReasons.first().isEmpty());
}

TEST_F(UT_CalculateSizeThread, test_run_batch_symlink_directory_not_traversed)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString rootPath = tempDir.path() + "/root";
    const QString outsidePath = tempDir.path() + "/outside";
    ASSERT_TRUE(QDir().mkpath(rootPath));
    ASSERT_TRUE(QDir().mkpath(outsidePath));
    QFile insideFile(rootPath + "/inside.txt");
    ASSERT_TRUE(insideFile.open(QIODevice::WriteOnly));
    insideFile.write(QByteArray(10, 'i'));
    insideFile.close();
    QFile outsideFile(outsidePath + "/big.txt");
    ASSERT_TRUE(outsideFile.open(QIODevice::WriteOnly));
    outsideFile.write(QByteArray(500, 'x'));
    outsideFile.close();
    ASSERT_TRUE(QFile::link(outsidePath, rootPath + "/link"));

    CalculateSizeThread thread(QStringList() << rootPath, QString(), QList<FileEntry>(), CompressOptions());
    thread.setBatchMode(true);
    thread.run();

    EXPECT_TRUE(thread.m_mapItemSizes.contains(rootPath));
    EXPECT_TRUE(thread.m_listFailedItems.isEmpty());
    // 指向外部目录的符号链接不得被递归统计，根目录大小只包含自身文件
    EXPECT_EQ(thread.m_qTotalSize, 10);
    EXPECT_EQ(thread.m_mapItemSizes.value(rootPath), 10);
    for (const FileEntry &entry : thread.m_listAllEntry) {
        EXPECT_FALSE(entry.strFullPath.contains("/outside/big.txt"));
    }
}

TEST_F(UT_CalculateSizeThread, test_run_batch_symlink_top_level_dir_not_traversed)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString outsidePath = tempDir.path() + "/outside";
    const QString linkPath = tempDir.path() + "/rootlink";
    ASSERT_TRUE(QDir().mkpath(outsidePath));
    QFile outsideFile(outsidePath + "/big.txt");
    ASSERT_TRUE(outsideFile.open(QIODevice::WriteOnly));
    outsideFile.write(QByteArray(500, 'x'));
    outsideFile.close();
    ASSERT_TRUE(QFile::link(outsidePath, linkPath));

    CalculateSizeThread thread(QStringList() << linkPath, QString(), QList<FileEntry>(), CompressOptions());
    thread.setBatchMode(true);
    thread.run();

    EXPECT_TRUE(thread.m_mapItemSizes.contains(linkPath));
    EXPECT_TRUE(thread.m_listFailedItems.isEmpty());
    EXPECT_EQ(thread.m_qTotalSize, 0);
    EXPECT_EQ(thread.m_mapItemSizes.value(linkPath), 0);
    bool bFoundTopLink = false;
    for (const FileEntry &entry : thread.m_listAllEntry) {
        if (entry.strFullPath == linkPath) {
            bFoundTopLink = true;
            EXPECT_FALSE(entry.isDirectory);
            EXPECT_EQ(entry.qSize, 0);
        }
        EXPECT_FALSE(entry.strFullPath.contains("/outside/big.txt"));
    }
    EXPECT_TRUE(bFoundTopLink);
}
