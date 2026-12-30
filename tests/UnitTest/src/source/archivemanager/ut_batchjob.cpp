// Copyright (C) 2019-2026 ~ 2026 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "batchjob.h"
#include "singlejob.h"
#include "uitools.h"
#include "ut_commonstub.h"

#include "gtest/src/stub.h"

#include <gtest/gtest.h>
#include <QTest>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QCoreApplication>

class FakeDoubleFinishInterface : public ReadWriteArchiveInterface
{
public:
    explicit FakeDoubleFinishInterface(QObject *parent = nullptr)
        : ReadWriteArchiveInterface(parent, QVariantList())
    {
        setWaitForFinishedSignal(true);
    }
    ~FakeDoubleFinishInterface() override = default;

    PluginFinishType list() override { return PFT_Nomral; }
    PluginFinishType testArchive() override { return PFT_Nomral; }
    PluginFinishType extractFiles(const QList<FileEntry> &, const ExtractionOptions &) override { return PFT_Nomral; }
    PluginFinishType addFiles(const QList<FileEntry> &, const CompressOptions &) override
    {
        emit signalFinished(PFT_Nomral);
        emit signalFinished(PFT_Nomral);
        return PFT_Nomral;
    }
    PluginFinishType moveFiles(const QList<FileEntry> &, const CompressOptions &) override { return PFT_Nomral; }
    PluginFinishType copyFiles(const QList<FileEntry> &, const CompressOptions &) override { return PFT_Nomral; }
    PluginFinishType deleteFiles(const QList<FileEntry> &) override { return PFT_Nomral; }
    PluginFinishType renameFiles(const QList<FileEntry> &) override { return PFT_Nomral; }
    PluginFinishType addComment(const QString &) override { return PFT_Nomral; }
    PluginFinishType updateArchiveData(const UpdateOptions &) override { return PFT_Nomral; }
    void pauseOperation() override {}
    void continueOperation() override {}
};

ReadOnlyArchiveInterface *fakeDoubleFinishCreateInterface_stub(const QString &, bool, UiTools::AssignPluginType)
{
    return new FakeDoubleFinishInterface();
}

/*******************************函数打桩************************************/
bool batchExtractJob_addExtractItem_stub(const QFileInfo &)
{
    return true;
}

/*******************************函数打桩************************************/

// 测试BatchExtractJob
class UT_BatchExtractJob : public ::testing::Test
{
public:
    UT_BatchExtractJob(): m_tester(nullptr) {}

public:
    virtual void SetUp()
    {
        m_tester = new BatchExtractJob;
    }

    virtual void TearDown()
    {
        delete m_tester;
    }

protected:
    BatchExtractJob *m_tester;
};

TEST_F(UT_BatchExtractJob, initTest)
{

}

TEST_F(UT_BatchExtractJob, test_addSubjob_001)
{
    EXPECT_EQ(m_tester->addSubjob(nullptr), false);
}

TEST_F(UT_BatchExtractJob, test_addSubjob_002)
{
    ExtractJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    EXPECT_EQ(m_tester->addSubjob(pJob), true);
}

TEST_F(UT_BatchExtractJob, test_removeSubjob_001)
{
    ExtractJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob);
    EXPECT_EQ(m_tester->removeSubjob(pJob), true);
}

TEST_F(UT_BatchExtractJob, test_removeSubjob_002)
{
    EXPECT_EQ(m_tester->removeSubjob(nullptr), false);
}

TEST_F(UT_BatchExtractJob, test_hasSubjobs)
{
    ExtractJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob);
    EXPECT_EQ(m_tester->hasSubjobs(), true);
}

TEST_F(UT_BatchExtractJob, test_subjobs)
{
    ExtractJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob);
    EXPECT_EQ(m_tester->subjobs(), m_tester->m_listSubjobs);
}

TEST_F(UT_BatchExtractJob, test_clearSubjobs)
{
    ExtractJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob);
    m_tester->clearSubjobs();
    EXPECT_EQ(m_tester->m_listSubjobs.isEmpty(), true);
}

TEST_F(UT_BatchExtractJob, test_doPause)
{
    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->doPause();
    EXPECT_NE(m_tester->m_pCurJob, nullptr);
}

TEST_F(UT_BatchExtractJob, test_doContinue)
{
    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->doContinue();
    EXPECT_NE(m_tester->m_pCurJob, nullptr);
}

TEST_F(UT_BatchExtractJob, test_start_001)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);
    m_tester->start();
    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 0);
}

TEST_F(UT_BatchExtractJob, test_start_002)
{
    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->start();

    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 0);
}

TEST_F(UT_BatchExtractJob, test_setExtractPath)
{
    m_tester->setExtractPath("/home/Desktop");
    EXPECT_EQ(m_tester->m_strExtractPath, "/home/Desktop");
}

TEST_F(UT_BatchExtractJob, test_setArchiveFiles)
{
    Stub stub;
    stub.set(ADDR(BatchExtractJob, addExtractItem), batchExtractJob_addExtractItem_stub);
    bool b = m_tester->setArchiveFiles(QStringList() << "1.zip" << "2.zip");
    EXPECT_EQ(b, true);
}

TEST_F(UT_BatchExtractJob, test_addExtractItem_001)
{
    ReadOnlyArchiveInterface *pIface = new LibzipPlugin(m_tester, QVariantList());
    Stub stub;
    CommonStub::stub_UiTools_createInterface(stub, pIface);

    EXPECT_EQ(m_tester->addExtractItem(QFileInfo("1.zip")), true);
}

TEST_F(UT_BatchExtractJob, test_addExtractItem_002)
{
    ReadOnlyArchiveInterface *pIface = new LibzipPlugin(m_tester, QVariantList());
    Stub stub;
    CommonStub::stub_UiTools_createInterface(stub, pIface);
    EXPECT_EQ(m_tester->addExtractItem(QFileInfo("1.tar.7z")), true);
}

TEST_F(UT_BatchExtractJob, test_slotHandleSingleJobProgress)
{
    m_tester->m_listFiles << "1.txt";
    m_tester->m_qBatchTotalSize = 1024;
    m_tester->m_iCurArchiveIndex = 0;
    m_tester->slotHandleSingleJobProgress(50);
}

TEST_F(UT_BatchExtractJob, test_slotHandleSingleJobCurFileName)
{
    m_tester->slotHandleSingleJobCurFileName("1.txt");
}

TEST_F(UT_BatchExtractJob, test_slotHandleSingleJobFinished_001)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);

    m_tester->m_pCurJob->m_eFinishedType = PFT_Error;
    m_tester->slotHandleSingleJobFinished();
}

TEST_F(UT_BatchExtractJob, test_slotHandleSingleJobFinished_002)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);

    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->slotHandleSingleJobFinished();
}

TEST_F(UT_BatchExtractJob, test_slotHandleSingleJobFinished_003)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->m_iCurArchiveIndex = 0;
    m_tester->m_listFiles << "1.txt" << "2.txt";
    m_tester->slotHandleSingleJobFinished();
}

TEST_F(UT_BatchExtractJob, test_doKill)
{
    EXPECT_EQ(m_tester->doKill(), false);
}

// 测试BatchCreateJob
class UT_BatchCreateJob : public ::testing::Test
{
public:
    UT_BatchCreateJob(): m_tester(nullptr) {}

public:
    virtual void SetUp()
    {
        m_tester = new BatchCreateJob;
    }

    virtual void TearDown()
    {
        delete m_tester;
    }

protected:
    BatchCreateJob *m_tester;
};

TEST_F(UT_BatchCreateJob, initTest)
{

}

TEST_F(UT_BatchCreateJob, test_setCompressOptions)
{
    CompressOptions options;
    options.iCompressionLevel = 5;
    m_tester->setCompressOptions(options);
    EXPECT_EQ(m_tester->m_stOptions.iCompressionLevel, 5);
}

TEST_F(UT_BatchCreateJob, test_setBatchTotalSize)
{
    m_tester->setBatchTotalSize(1024);
    EXPECT_EQ(m_tester->m_qBatchTotalSize, 1024);
}

TEST_F(UT_BatchCreateJob, test_setMapItemSizes)
{
    QMap<QString, qint64> mapSizes;
    mapSizes["file1.txt"] = 100;
    mapSizes["file2.txt"] = 200;
    m_tester->setMapItemSizes(mapSizes);
    EXPECT_EQ(m_tester->m_mapItemSizes["file1.txt"], 100);
    EXPECT_EQ(m_tester->m_mapItemSizes["file2.txt"], 200);
}

bool batchCreateJob_addCreateItem_stub_true(const QString &, const QString &, UiTools::AssignPluginType)
{
    return true;
}

bool batchCreateJob_addCreateItem_stub_false(const QString &, const QString &, UiTools::AssignPluginType)
{
    return false;
}

ReadOnlyArchiveInterface *g_batchCreateJob_overwriteInterface = nullptr;

ReadOnlyArchiveInterface *uiTools_createWriteInterfaceByExtension_stub(const QString &, UiTools::AssignPluginType)
{
    return g_batchCreateJob_overwriteInterface;
}

TEST_F(UT_BatchCreateJob, test_setArchiveFiles)
{
    Stub stub;
    stub.set(ADDR(BatchCreateJob, addCreateItem), batchCreateJob_addCreateItem_stub_true);
    bool b = m_tester->setArchiveFiles(QStringList() << "1.txt" << "2.txt", QStringList() << "1.7z" << "2.7z", UiTools::APT_Cli7z);
    EXPECT_EQ(b, true);
}

TEST_F(UT_BatchCreateJob, test_setArchiveFiles_empty)
{
    Stub stub;
    stub.set(ADDR(BatchCreateJob, addCreateItem), batchCreateJob_addCreateItem_stub_false);
    bool b = m_tester->setArchiveFiles(QStringList() << "1.txt", QStringList() << "1.7z", UiTools::APT_Cli7z);
    EXPECT_EQ(b, true);
    EXPECT_EQ(m_tester->m_iFailedCount, 1);
    EXPECT_EQ(m_tester->m_listFailedItems.isEmpty(), false);
    EXPECT_EQ(m_tester->m_listFiles.isEmpty(), true);
    EXPECT_EQ(m_tester->m_listTargetPaths.isEmpty(), true);
}

TEST_F(UT_BatchCreateJob, test_start_empty)
{
    m_tester->start();
    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 0);
}

TEST_F(UT_BatchCreateJob, test_start_with_subjob)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);
    ExtractJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob);
    m_tester->m_listFiles << "1.txt";
    m_tester->start();
    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 0);
}

TEST_F(UT_BatchCreateJob, test_doKill)
{
    EXPECT_EQ(m_tester->doKill(), false);
}

TEST_F(UT_BatchCreateJob, test_doKill_with_curJob)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);
    JobStub::stub_ArchiveJob_kill(stub);
    ExtractJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob);
    m_tester->m_pCurJob = pJob;
    EXPECT_EQ(m_tester->doKill(), false);
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobProgress)
{
    m_tester->m_listFiles << "1.txt";
    m_tester->m_qBatchTotalSize = 1024;
    m_tester->m_iCurArchiveIndex = 0;
    m_tester->m_mapItemSizes["1.txt"] = 512;
    m_tester->slotHandleSingleJobProgress(50);
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobCurFileName)
{
    m_tester->slotHandleSingleJobCurFileName("1.txt");
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_normal)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->m_listFiles << "1.txt";
    m_tester->m_listTargetPaths << "1.7z";
    m_tester->slotHandleSingleJobFinished();
    EXPECT_EQ(m_tester->m_iSuccessCount, 1);
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_error)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->m_pCurJob->m_eFinishedType = PFT_Error;
    m_tester->m_listFiles << "1.txt";
    m_tester->m_listTargetPaths << "1.7z";
    m_tester->slotHandleSingleJobFinished();
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_cancel)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->m_pCurJob->m_eFinishedType = PFT_Cancel;
    m_tester->m_listFiles << "1.txt";
    m_tester->m_listTargetPaths << "1.7z";
    m_tester->slotHandleSingleJobFinished();
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_all_done)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->m_listFiles << "1.txt";
    m_tester->m_listTargetPaths << "1.7z";
    m_tester->slotHandleSingleJobFinished();
    EXPECT_EQ(m_tester->m_iSuccessCount, 1);
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_next)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    ExtractJob *pJob1 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    ExtractJob *pJob2 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob1);
    m_tester->addSubjob(pJob2);
    m_tester->m_pCurJob = pJob1;
    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->m_listFiles << "1.txt" << "2.txt";
    m_tester->m_listTargetPaths << "1.7z" << "2.7z";
    m_tester->m_qBatchTotalSize = 1024;
    m_tester->m_mapItemSizes["2.txt"] = 512;
    m_tester->m_mapItemSizes["1.txt"] = 512;
    m_tester->slotHandleSingleJobFinished();
    EXPECT_EQ(m_tester->m_iSuccessCount, 1);
    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 1);
    // m_dLastPercentage should reflect the completed file (1.txt), not the next file (2.txt)
    EXPECT_GT(m_tester->m_dLastPercentage, 0.0);
}

bool batchCreateJob_addCreateItem_stub_mixed(void *obj, const QString &strSource, const QString &, UiTools::AssignPluginType)
{
    Q_UNUSED(obj);
    return strSource == "2.txt";
}

TEST_F(UT_BatchCreateJob, test_setArchiveFiles_mixed)
{
    Stub stub;
    stub.set(ADDR(BatchCreateJob, addCreateItem), batchCreateJob_addCreateItem_stub_mixed);
    bool b = m_tester->setArchiveFiles(
        QStringList() << "1.txt" << "2.txt" << "3.txt",
        QStringList() << "1.7z" << "2.7z" << "3.7z",
        UiTools::APT_Cli7z);
    EXPECT_EQ(b, true);
    EXPECT_EQ(m_tester->m_iFailedCount, 2);
    EXPECT_EQ(m_tester->m_listFailedItems.size(), 2);
    EXPECT_EQ(m_tester->m_listFailedReasons.size(), 2);
}

TEST_F(UT_BatchCreateJob, test_addCreateItem_success)
{
    ReadOnlyArchiveInterface *pIface = new LibzipPlugin(m_tester, QVariantList());
    Stub stub;
    CommonStub::stub_UiTools_createInterface(stub, pIface);
    bool b = m_tester->addCreateItem("1.txt", "1.7z", UiTools::APT_Cli7z);
    EXPECT_EQ(b, true);
    EXPECT_EQ(m_tester->m_listFiles.size(), 1);
    EXPECT_EQ(m_tester->m_listFiles[0], "1.txt");
    EXPECT_EQ(m_tester->m_listTargetPaths.size(), 1);
    EXPECT_EQ(m_tester->m_listTargetPaths[0], "1.7z");
    EXPECT_EQ(m_tester->subjobs().count(), 1);
}

TEST_F(UT_BatchCreateJob, test_addCreateItem_fail)
{
    Stub stub;
    CommonStub::stub_UiTools_createInterface(stub, nullptr);
    bool b = m_tester->addCreateItem("1.txt", "1.7z", UiTools::APT_Cli7z);
    EXPECT_EQ(b, false);
    EXPECT_EQ(m_tester->m_listFiles.isEmpty(), true);
    EXPECT_EQ(m_tester->m_listTargetPaths.isEmpty(), true);
    EXPECT_EQ(m_tester->subjobs().count(), 0);
}

// start() with no subtasks should emit signalJobFinshed
TEST_F(UT_BatchCreateJob, test_start_empty_emits_finish)
{
    bool bSignalReceived = false;
    QObject::connect(m_tester, &ArchiveJob::signalJobFinshed, [&bSignalReceived]() {
        bSignalReceived = true;
    });
    m_tester->start();
    EXPECT_EQ(bSignalReceived, true);
    EXPECT_EQ(m_tester->m_eFinishedType, PFT_Error);
}

// cancel branch should remove subjob from list without double-delete
TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_cancel_no_crash)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->m_pCurJob->m_eFinishedType = PFT_Cancel;
    m_tester->m_listFiles << "1.txt";
    m_tester->m_listTargetPaths << "/tmp/test_cancel.7z";
    m_tester->slotHandleSingleJobFinished();

    // After cancel, m_pCurJob should be null and subjobs list should be empty
    EXPECT_EQ(m_tester->m_pCurJob, nullptr);
    EXPECT_EQ(m_tester->hasSubjobs(), false);
    EXPECT_EQ(m_tester->m_iFailedCount, 1);
    EXPECT_EQ(m_tester->m_eFinishedType, PFT_Cancel);
}

// removeSubjobFromList should remove from list without deleting
TEST_F(UT_BatchCreateJob, test_removeSubjobFromList)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    ArchiveJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob);
    EXPECT_EQ(m_tester->hasSubjobs(), true);

    // removeSubjobFromList should remove from list but not delete
    m_tester->m_pCurJob = pJob;
    m_tester->removeSubjobFromList(pJob);
    EXPECT_EQ(m_tester->hasSubjobs(), false);
    EXPECT_EQ(m_tester->m_pCurJob, nullptr);
    // Job should still be valid (not deleted by removeSubjobFromList)
    delete pJob;
}

// cancel with multiple subjobs - remaining subjobs should still be cleaned up
TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_cancel_with_remaining)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    ExtractJob *pJob1 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    ExtractJob *pJob2 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob1);
    m_tester->addSubjob(pJob2);
    m_tester->m_pCurJob = pJob1;
    m_tester->m_pCurJob->m_eFinishedType = PFT_Cancel;
    m_tester->m_listFiles << "1.txt" << "2.txt";
    m_tester->m_listTargetPaths << "/tmp/test1.7z" << "/tmp/test2.7z";

    m_tester->slotHandleSingleJobFinished();

    // Cancel should stop the entire batch
    EXPECT_EQ(m_tester->m_pCurJob, nullptr);
    EXPECT_EQ(m_tester->m_eFinishedType, PFT_Cancel);
}

// Progress: m_dLastPercentage should accumulate completed file's size, not next file's
TEST_F(UT_BatchCreateJob, test_progress_uses_completed_file_size)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    // Two files: file1 (size 300), file2 (size 700), total 1000
    ExtractJob *pJob1 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    ExtractJob *pJob2 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob1);
    m_tester->addSubjob(pJob2);
    m_tester->m_pCurJob = pJob1;
    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->m_listFiles << "file1.txt" << "file2.txt";
    m_tester->m_listTargetPaths << "/tmp/file1.7z" << "/tmp/file2.7z";
    m_tester->m_qBatchTotalSize = 1000;
    m_tester->m_mapItemSizes["file1.txt"] = 300;
    m_tester->m_mapItemSizes["file2.txt"] = 700;
    m_tester->m_dLastPercentage = 0.0;

    m_tester->slotHandleSingleJobFinished();

    // After file1 completes, m_dLastPercentage should be 300/1000*100 = 30, not 700/1000*100 = 70
    EXPECT_EQ(m_tester->m_iSuccessCount, 1);
    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 1);
    EXPECT_NEAR(m_tester->m_dLastPercentage, 30.0, 0.01);
}

// Verify signalQuery is properly forwarded from BatchCreateJob (inherited from ArchiveJob)
TEST_F(UT_BatchCreateJob, test_signalQuery_forwarded)
{
    bool signalReceived = false;
    QObject::connect(m_tester, &BatchCreateJob::signalQuery, [&signalReceived](Query *) {
        signalReceived = true;
    });
    emit m_tester->signalQuery(nullptr);
    EXPECT_EQ(signalReceived, true);
}

TEST_F(UT_BatchCreateJob, test_setArchiveFiles_size_mismatch)
{
    const bool b = m_tester->setArchiveFiles(QStringList() << "1.txt" << "2.txt",
                                             QStringList() << "1.7z",
                                             UiTools::APT_Cli7z);
    EXPECT_EQ(b, false);
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_split_success_path)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    CompressOptions options;
    options.bSplit = true;
    m_tester->setCompressOptions(options);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->m_listFiles << "1.txt";
    m_tester->m_listTargetPaths << "/tmp/test_split.7z";
    m_tester->slotHandleSingleJobFinished();

    ASSERT_EQ(m_tester->m_listSuccessPaths.size(), 1);
    EXPECT_EQ(m_tester->m_listSuccessPaths.first(), QString("/tmp/test_split.7z.001"));
}

TEST_F(UT_BatchCreateJob, test_start_with_precalc_failures)
{
    int iSuccessCount = -1;
    int iFailedCount = -1;
    QStringList listFailedItems;
    QStringList listFailedReasons;
    QObject::connect(m_tester, &BatchCreateJob::signalBatchSummary,
                     [&](int iSuccess, int iFailed, const QStringList &items,
                         const QStringList &reasons, const QStringList &) {
        iSuccessCount = iSuccess;
        iFailedCount = iFailed;
        listFailedItems = items;
        listFailedReasons = reasons;
    });

    m_tester->setPreCalcFailures(QStringList() << "/tmp/missing.txt",
                                 QStringList() << "not exists");
    m_tester->start();

    EXPECT_EQ(iSuccessCount, 0);
    EXPECT_EQ(iFailedCount, 1);
    EXPECT_EQ(listFailedItems, QStringList() << "/tmp/missing.txt");
    EXPECT_EQ(listFailedReasons, QStringList() << "not exists");
    EXPECT_EQ(m_tester->m_eFinishedType, PFT_Error);
}

TEST_F(UT_BatchCreateJob, test_progress_advances_after_failure)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    ExtractJob *pJob1 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    ExtractJob *pJob2 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob1);
    m_tester->addSubjob(pJob2);
    m_tester->m_pCurJob = pJob1;
    m_tester->m_pCurJob->m_eFinishedType = PFT_Error;
    m_tester->m_listFiles << "/tmp/nonexistent_file1.txt" << "/tmp/nonexistent_file2.txt";
    m_tester->m_listTargetPaths << "/tmp/nonexistent_1.7z" << "/tmp/nonexistent_2.7z";
    m_tester->m_qBatchTotalSize = 1000;
    m_tester->m_mapItemSizes["/tmp/nonexistent_file1.txt"] = 300;
    m_tester->m_mapItemSizes["/tmp/nonexistent_file2.txt"] = 700;
    m_tester->m_dLastPercentage = 0.0;

    m_tester->slotHandleSingleJobFinished();

    EXPECT_EQ(m_tester->m_iFailedCount, 1);
    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 1);
    EXPECT_NEAR(m_tester->m_dLastPercentage, 30.0, 0.01);
}

TEST_F(UT_BatchCreateJob, test_existingTargetFiles_split_matches_numeric_volumes)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString targetPath = tempDir.path() + "/archive[1].7z";
    const QStringList expected = QStringList()
            << targetPath
            << targetPath + ".001"
            << targetPath + ".100";
    for (const QString &path : expected) {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("x");
    }
    const QStringList ignored = QStringList()
            << tempDir.path() + "/archive[1].7z.backup"
            << targetPath + ".1"
            << targetPath + ".201"
            << targetPath + ".2024";
    for (const QString &path : ignored) {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("x");
    }

    const QStringList result = BatchCreateJob::existingTargetFiles(targetPath, true);
    EXPECT_EQ(result, expected);
}

TEST_F(UT_BatchCreateJob, test_slotHandleSingleJobFinished_duplicate_ignored)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    m_tester->m_pCurJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(m_tester->m_pCurJob);
    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->m_listFiles << "1.txt" << "2.txt";
    m_tester->m_listTargetPaths << "1.7z" << "2.7z";
    ExtractJob *pNext = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pNext);
    m_tester->m_iCurArchiveIndex = 0;

    // 在信号回调中直接调用两次（sender=nullptr）
    m_tester->slotHandleSingleJobFinished();
    const int iFailedBefore = m_tester->m_iFailedCount;
    const int iSuccessBefore = m_tester->m_iSuccessCount;
    // 模拟重复通知：当前项已置空，不能再次推进
    m_tester->slotHandleSingleJobFinished();
    EXPECT_EQ(m_tester->m_iFailedCount, iFailedBefore);
    EXPECT_EQ(m_tester->m_iSuccessCount, iSuccessBefore);
    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 1);
}

TEST_F(UT_BatchCreateJob, test_doKill_does_not_delete_running_child_immediately)
{
    Stub stub;
    JobStub::stub_SingleJob_start(stub);
    JobStub::stub_ArchiveJob_kill(stub);
    ExtractJob *pJob = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob);
    m_tester->m_pCurJob = pJob;
    m_tester->doKill();
    // doKill 不删除子 Job，交由子任务结束后统一清理
    EXPECT_EQ(m_tester->m_pCurJob, pJob);
}

TEST_F(UT_BatchCreateJob, test_start_deletes_overwrite_target_per_item)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString target1 = tempDir.path() + "/1.7z";
    const QString target2 = tempDir.path() + "/2.7z";
    const QStringList targets = QStringList() << target1 << target2;
    for (const QString &path : targets) {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.close();
    }

    Stub stub;
    JobStub::stub_SingleJob_start(stub);
    ExtractJob *pJob1 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    ExtractJob *pJob2 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob1);
    m_tester->addSubjob(pJob2);
    m_tester->m_listFiles << "1.txt" << "2.txt";
    m_tester->m_listTargetPaths << target1 << target2;
    m_tester->setOverwriteTargets(targets);

    m_tester->start();
    // 只删除当前即将压缩项的旧包，后续项旧包保持到各自启动前
    EXPECT_FALSE(QFile::exists(target1));
    EXPECT_TRUE(QFile::exists(target2));

    m_tester->m_pCurJob->m_eFinishedType = PFT_Nomral;
    m_tester->slotHandleSingleJobFinished();
    EXPECT_TRUE(QFile::exists(target2));

    m_tester->launchNextJob();
    EXPECT_FALSE(QFile::exists(target2));
}

TEST_F(UT_BatchCreateJob, test_addCreateItem_overwrite_uses_extension_interface)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString sourcePath = tempDir.path() + "/report.txt";
    const QString targetPath = tempDir.path() + "/report.7z";
    QFile source(sourcePath);
    ASSERT_TRUE(source.open(QIODevice::WriteOnly));
    source.close();
    QFile target(targetPath);
    ASSERT_TRUE(target.open(QIODevice::WriteOnly));
    target.close();

    g_batchCreateJob_overwriteInterface = new LibzipPlugin(m_tester, QVariantList());
    Stub stub;
    stub.set((ReadOnlyArchiveInterface * (*)(const QString &, UiTools::AssignPluginType))
             ADDR(UiTools, createWriteInterfaceByExtension),
             uiTools_createWriteInterfaceByExtension_stub);

    m_tester->setOverwriteTargets(QStringList() << targetPath);
    const bool b = m_tester->addCreateItem(sourcePath, targetPath, UiTools::APT_Cli7z);
    EXPECT_EQ(b, true);
    EXPECT_EQ(m_tester->m_listFiles, QStringList() << sourcePath);
    EXPECT_EQ(m_tester->m_listTargetPaths, QStringList() << targetPath);
    EXPECT_TRUE(QFile::exists(targetPath));
    g_batchCreateJob_overwriteInterface = nullptr;
}

TEST_F(UT_BatchCreateJob, test_start_remove_overwrite_target_failure_skips_item)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    // 目标路径为目录，removeCurrentOverwriteTarget 会判定无法删除
    const QString target1 = tempDir.path() + "/1.7z";
    const QString target2 = tempDir.path() + "/2.7z";
    ASSERT_TRUE(QDir().mkpath(target1));
    ASSERT_TRUE(QDir().mkpath(target2));

    Stub stub;
    JobStub::stub_SingleJob_start(stub);

    ExtractJob *pJob1 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    ExtractJob *pJob2 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob1);
    m_tester->addSubjob(pJob2);
    m_tester->m_listFiles << "1.txt" << "2.txt";
    m_tester->m_listTargetPaths << target1 << target2;
    m_tester->setOverwriteTargets(QStringList() << target1 << target2);

    m_tester->start();
    EXPECT_EQ(m_tester->m_iFailedCount, 2);
    EXPECT_EQ(m_tester->m_iSuccessCount, 0);
    EXPECT_EQ(m_tester->m_iCurArchiveIndex, 2);
    EXPECT_EQ(m_tester->m_pCurJob, nullptr);
    EXPECT_EQ(m_tester->m_eFinishedType, PFT_Error);
    EXPECT_TRUE(QDir(target1).exists());
    EXPECT_TRUE(QDir(target2).exists());
}

TEST_F(UT_BatchCreateJob, test_cancel_keeps_next_overwrite_target)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString target1 = tempDir.path() + "/1.7z";
    const QString target2 = tempDir.path() + "/2.7z";
    const QStringList targets = QStringList() << target1 << target2;
    for (const QString &path : targets) {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.close();
    }

    Stub stub;
    JobStub::stub_SingleJob_start(stub);
    ExtractJob *pJob1 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    ExtractJob *pJob2 = new ExtractJob(QList<FileEntry>(), nullptr, ExtractionOptions());
    m_tester->addSubjob(pJob1);
    m_tester->addSubjob(pJob2);
    m_tester->m_listFiles << "1.txt" << "2.txt";
    m_tester->m_listTargetPaths << target1 << target2;
    m_tester->setOverwriteTargets(targets);

    m_tester->start();
    EXPECT_FALSE(QFile::exists(target1));
    m_tester->m_pCurJob->m_eFinishedType = PFT_Cancel;
    m_tester->m_pCurJob->m_eErrorType = ET_UserCancelOpertion;
    m_tester->slotHandleSingleJobFinished();
    // 后续尚未启动项的旧包不能被提前删除
    EXPECT_TRUE(QFile::exists(target2));
    EXPECT_EQ(m_tester->m_iSuccessCount, 0);
    EXPECT_EQ(m_tester->m_iFailedCount, 1);
    EXPECT_EQ(m_tester->m_eFinishedType, PFT_Cancel);
}

TEST_F(UT_BatchCreateJob, test_real_double_finish_signal_counts_once)
{
    Stub stub;
    stub.set((ReadOnlyArchiveInterface * (*)(const QString &, bool, UiTools::AssignPluginType))
             ADDR(UiTools, createInterface),
             fakeDoubleFinishCreateInterface_stub);

    QStringList files = QStringList() << "/tmp/source1.txt" << "/tmp/source2.txt";
    QStringList targets = QStringList() << "/tmp/out1.7z" << "/tmp/out2.7z";
    ASSERT_TRUE(m_tester->setArchiveFiles(files, targets, UiTools::APT_Auto));
    m_tester->start();
    QTest::qWait(20);
    QCoreApplication::processEvents();
    EXPECT_EQ(m_tester->m_iSuccessCount, 2);
    EXPECT_EQ(m_tester->m_iFailedCount, 0);
    EXPECT_EQ(m_tester->m_eFinishedType, PFT_Nomral);
}
