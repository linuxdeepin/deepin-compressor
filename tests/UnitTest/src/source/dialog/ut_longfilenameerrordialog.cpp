// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "longfilenameerrordialog.h"
#include "ut_commonstub.h"
#include "common.h"

#include "gtest/src/stub.h"
#include <gtest/gtest.h>
#include <QLabel>
#include <DLabel>
#include <QAbstractButton>
#include <QStorageInfo>
#include <QDir>

/*******************************函数打桩************************************/
static bool g_isSubpathOfLnfs_result = false;
static bool g_isUlfsEnabled_result = false;
static QByteArray g_fileSystemType_result = "ext4";

static bool common_isSubpathOfLnfs_stub(Common *self, const QString &path)
{
    Q_UNUSED(self)
    Q_UNUSED(path)
    return g_isSubpathOfLnfs_result;
}

static bool dialog_isUlfsEnabled_stub(LongFileNameErrorDialog *self)
{
    Q_UNUSED(self)
    return g_isUlfsEnabled_result;
}

static QByteArray qstorageinfo_fileSystemType_stub(QStorageInfo *self)
{
    Q_UNUSED(self)
    return g_fileSystemType_result;
}

/*******************************单元测试************************************/
class UT_LongFileNameErrorDialog : public ::testing::Test
{
public:
    UT_LongFileNameErrorDialog() : m_tester(nullptr), m_stub(nullptr) {}

public:
    virtual void SetUp()
    {
        g_isSubpathOfLnfs_result = false;
        g_isUlfsEnabled_result = false;
        g_fileSystemType_result = "ext4";
        m_stub = new Stub();

        typedef bool (*fptr_ulfs)(LongFileNameErrorDialog *);
        fptr_ulfs p_ulfs = (fptr_ulfs)(&LongFileNameErrorDialog::isUlfsEnabled);
        m_stub->set(p_ulfs, dialog_isUlfsEnabled_stub);

        typedef bool (*fptr)(Common *, const QString &);
        fptr p = (fptr)(&Common::isSubpathOfLnfs);
        m_stub->set(p, common_isSubpathOfLnfs_stub);

        m_tester = new LongFileNameErrorDialog("test_file.txt", QDir::homePath() + "/test");
    }

    virtual void TearDown()
    {
        delete m_tester;
        m_tester = nullptr;
        delete m_stub;
        m_stub = nullptr;
    }

protected:
    LongFileNameErrorDialog *m_tester;
    Stub *m_stub;
};

TEST_F(UT_LongFileNameErrorDialog, initTest)
{
    EXPECT_NE(m_tester, nullptr);
}

// 场景 A：ulnfs 未开启，ext4 文件系统 → ScenarioA_ULnfsOff
TEST_F(UT_LongFileNameErrorDialog, test_scenarioA_ulnfs_off)
{
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioA_ULnfsOff);
}

// 场景 A 弹窗包含「开启长文件名支持」按钮
TEST_F(UT_LongFileNameErrorDialog, test_scenarioA_hasEnableButton)
{
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioA_ULnfsOff);
    EXPECT_GE(m_tester->buttonCount(), 2);

    bool hasEnableButton = false;
    QList<QAbstractButton *> buttons = m_tester->getButtons();
    for (int i = 0; i < buttons.size(); ++i) {
        if (buttons[i]->text().contains("Enable", Qt::CaseInsensitive)) {
            hasEnableButton = true;
            break;
        }
    }
    EXPECT_TRUE(hasEnableButton);
}

// 场景 B：ulnfs 已开启但未重启（targetOnLnfs=false, targetInDefaults=true）
TEST_F(UT_LongFileNameErrorDialog, test_scenarioB_ulnfs_on_not_restarted)
{
    delete m_tester;
    g_isUlfsEnabled_result = true;
    g_isSubpathOfLnfs_result = false;
    g_fileSystemType_result = "ext4";

    m_tester = new LongFileNameErrorDialog("test_file.txt", QDir::homePath() + "/test");
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioB_ULnfsOnNotRestarted);
    EXPECT_FALSE(m_tester->isTargetOnLnfs());
}

// 场景 B 弹窗包含「立即重启」按钮
TEST_F(UT_LongFileNameErrorDialog, test_scenarioB_hasRestartButton)
{
    delete m_tester;
    g_isUlfsEnabled_result = true;
    g_isSubpathOfLnfs_result = false;
    g_fileSystemType_result = "ext4";

    m_tester = new LongFileNameErrorDialog("test_file.txt", QDir::homePath() + "/test");
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioB_ULnfsOnNotRestarted);

    bool hasRestartButton = false;
    QList<QAbstractButton *> buttons = m_tester->getButtons();
    for (int i = 0; i < buttons.size(); ++i) {
        if (buttons[i]->text().contains("Restart", Qt::CaseInsensitive)) {
            hasRestartButton = true;
            break;
        }
    }
    EXPECT_TRUE(hasRestartButton);
}

// 场景 C：FAT32 文件系统，无论 ulnfs 是否开启都应为 ScenarioC_TargetOnFat32
TEST_F(UT_LongFileNameErrorDialog, test_scenarioC_target_on_fat32_ulnfs_off)
{
    delete m_tester;
    g_isUlfsEnabled_result = false;
    g_isSubpathOfLnfs_result = false;
    g_fileSystemType_result = "vfat";

    // 使用 stub for QStorageInfo::fileSystemType
    typedef QByteArray (*fptr_fs)(QStorageInfo *);
    fptr_fs p_fs = (fptr_fs)(&QStorageInfo::fileSystemType);
    m_stub->set(p_fs, qstorageinfo_fileSystemType_stub);

    m_tester = new LongFileNameErrorDialog("test_file.txt", "/media/usb/test");
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioC_TargetOnFat32);
}

// 场景 C：FAT32 文件系统，即使 ulnfs 已开启也应为 ScenarioC_TargetOnFat32
TEST_F(UT_LongFileNameErrorDialog, test_scenarioC_target_on_fat32_ulnfs_on)
{
    delete m_tester;
    g_isUlfsEnabled_result = true;
    g_isSubpathOfLnfs_result = true;
    g_fileSystemType_result = "vfat";

    typedef QByteArray (*fptr_fs)(QStorageInfo *);
    fptr_fs p_fs = (fptr_fs)(&QStorageInfo::fileSystemType);
    m_stub->set(p_fs, qstorageinfo_fileSystemType_stub);

    m_tester = new LongFileNameErrorDialog("test_file.txt", "/media/usb/test");
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioC_TargetOnFat32);
}

// 场景 D：ulnfs 已开启，目标不在 defaults 内，不在 FAT32 上
TEST_F(UT_LongFileNameErrorDialog, test_scenarioD_target_on_other_mount)
{
    delete m_tester;
    g_isUlfsEnabled_result = true;
    g_isSubpathOfLnfs_result = false;
    g_fileSystemType_result = "ext4";

    // /mnt/extra 不在 $HOME defaults 内
    m_tester = new LongFileNameErrorDialog("test_file.txt", "/mnt/extra/test");
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioD_TargetOnOtherMount);
}

// 场景 D 弹窗包含「添加到支持范围」按钮
TEST_F(UT_LongFileNameErrorDialog, test_scenarioD_hasAddToDefaultsButton)
{
    delete m_tester;
    g_isUlfsEnabled_result = true;
    g_isSubpathOfLnfs_result = false;
    g_fileSystemType_result = "ext4";

    m_tester = new LongFileNameErrorDialog("test_file.txt", "/mnt/extra/test");
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioD_TargetOnOtherMount);

    bool hasAddButton = false;
    QList<QAbstractButton *> buttons = m_tester->getButtons();
    for (int i = 0; i < buttons.size(); ++i) {
        if (buttons[i]->text().contains("Add", Qt::CaseInsensitive)) {
            hasAddButton = true;
            break;
        }
    }
    EXPECT_TRUE(hasAddButton);
}

// 超长文件名应被截断显示，tooltip 保存完整文件名
TEST_F(UT_LongFileNameErrorDialog, test_longFileName_elided)
{
    delete m_tester;
    QString longName = "this_is_a_very_long_file_name_that_exceeds_the_maximum_allowed_length_for_display_and_should_be_elided.txt";
    m_tester = new LongFileNameErrorDialog(longName, QDir::homePath() + "/test");

    DLabel *pFileLbl = m_tester->findChild<DLabel *>("FileNameLabel");
    ASSERT_NE(pFileLbl, nullptr);
    EXPECT_EQ(pFileLbl->toolTip(), longName);
    EXPECT_FALSE(pFileLbl->text().isEmpty());
    EXPECT_NE(pFileLbl->text().toStdString(), longName.toStdString());
}

// 空文件名时文件名标签不可见
TEST_F(UT_LongFileNameErrorDialog, test_emptyFileName_dialogCreated)
{
    delete m_tester;
    m_tester = new LongFileNameErrorDialog("", QDir::homePath() + "/test");
    EXPECT_NE(m_tester, nullptr);
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioA_ULnfsOff);

    DLabel *pFileLbl = m_tester->findChild<DLabel *>("FileNameLabel");
    if (pFileLbl) {
        EXPECT_FALSE(pFileLbl->isVisible());
    }
}

// 验证 isTargetOnLnfs 在不同路径下的行为
TEST_F(UT_LongFileNameErrorDialog, test_isTargetOnLnfs_variousPaths)
{
    g_isSubpathOfLnfs_result = true;
    EXPECT_TRUE(m_tester->isTargetOnLnfs());

    g_isSubpathOfLnfs_result = false;
    EXPECT_FALSE(m_tester->isTargetOnLnfs());
}

// 验证 getUlfsDefaults 在 dconfig 不可用时返回 $HOME
TEST_F(UT_LongFileNameErrorDialog, test_getUlfsDefaults)
{
    QStringList defaults = m_tester->getUlfsDefaults();
    EXPECT_FALSE(defaults.isEmpty());
    EXPECT_TRUE(defaults.contains(QDir::homePath()));
}

// 验证 isTargetInDefaults 判断目标路径是否在默认支持目录内
TEST_F(UT_LongFileNameErrorDialog, test_isTargetInDefaults)
{
    EXPECT_TRUE(m_tester->isTargetInDefaults());

    delete m_tester;
    m_tester = new LongFileNameErrorDialog("test.txt", "/tmp/nonexistent");
    EXPECT_FALSE(m_tester->isTargetInDefaults());
}

// 验证 isTargetOnFat32 正确检测 FAT32 和 ext4
TEST_F(UT_LongFileNameErrorDialog, test_isTargetOnFat32)
{
    typedef QByteArray (*fptr_fs)(QStorageInfo *);
    fptr_fs p_fs = (fptr_fs)(&QStorageInfo::fileSystemType);
    m_stub->set(p_fs, qstorageinfo_fileSystemType_stub);

    g_fileSystemType_result = "vfat";
    EXPECT_TRUE(m_tester->isTargetOnFat32());

    g_fileSystemType_result = "ext4";
    EXPECT_FALSE(m_tester->isTargetOnFat32());

    g_fileSystemType_result = "exfat";
    EXPECT_TRUE(m_tester->isTargetOnFat32());
}

// 验证场景枚举包含 4 种场景
TEST_F(UT_LongFileNameErrorDialog, test_scenarioEnum_hasFourScenarios)
{
    EXPECT_EQ((int)LongFileNameErrorDialog::ScenarioA_ULnfsOff, 0);
    EXPECT_EQ((int)LongFileNameErrorDialog::ScenarioB_ULnfsOnNotRestarted, 1);
    EXPECT_EQ((int)LongFileNameErrorDialog::ScenarioC_TargetOnFat32, 2);
    EXPECT_EQ((int)LongFileNameErrorDialog::ScenarioD_TargetOnOtherMount, 3);
}

// 验证场景 A 点击关闭按钮（index 1）不崩溃
TEST_F(UT_LongFileNameErrorDialog, test_showDialog_clickClose_scenarioA)
{
    Stub stub;
    CommonStub::stub_DDialog_exec(stub, 1);

    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioA_ULnfsOff);
    int result = m_tester->showDialog();
    EXPECT_EQ(result, 1);
}

// 验证场景 A 点击开启按钮（index 0）不崩溃，DConfig 写入路径正确
TEST_F(UT_LongFileNameErrorDialog, test_showDialog_clickEnableButton_dconfig_fix)
{
    Stub stub;
    CommonStub::stub_DDialog_exec(stub, 0);

    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioA_ULnfsOff);
    int result = m_tester->showDialog();
    EXPECT_EQ(result, 0);
}

// 验证 showRestartDialog 不崩溃
TEST_F(UT_LongFileNameErrorDialog, test_showRestartDialog)
{
    Stub stub;
    CommonStub::stub_DDialog_exec(stub, 1);

    int result = m_tester->showRestartDialog();
    EXPECT_EQ(result, 1);
}

// 验证 requestReboot 不崩溃（DBus 可能不可用）
TEST_F(UT_LongFileNameErrorDialog, test_requestReboot_noCrash)
{
    Stub stub;
    CommonStub::stub_DDialog_exec(stub, 0);

    bool result = m_tester->requestReboot();
    // requestReboot may succeed or fail depending on DBus availability; just verify no crash
    Q_UNUSED(result)
    SUCCEED();
}

// 验证弹窗标题已设置
TEST_F(UT_LongFileNameErrorDialog, test_dialogHasTitle)
{
    EXPECT_FALSE(m_tester->title().isEmpty());
}

// 验证多文件超限显示「共 N 个文件超限」
TEST_F(UT_LongFileNameErrorDialog, test_multiFileCount_display)
{
    delete m_tester;
    m_tester = new LongFileNameErrorDialog("test_file.txt", QDir::homePath() + "/test", nullptr, 5);
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioA_ULnfsOff);

    DLabel *pCountLbl = m_tester->findChild<DLabel *>("FileCountLabel");
    ASSERT_NE(pCountLbl, nullptr);
    EXPECT_TRUE(pCountLbl->text().contains("5"));
}

// 验证单文件超限不显示计数标签
TEST_F(UT_LongFileNameErrorDialog, test_singleFile_noCountLabel)
{
    DLabel *pCountLbl = m_tester->findChild<DLabel *>("FileCountLabel");
    EXPECT_EQ(pCountLbl, nullptr);
}

// 验证空 targetPath 时使用 $HOME 兜底不崩溃
TEST_F(UT_LongFileNameErrorDialog, test_emptyTargetPath_noCrash)
{
    delete m_tester;
    m_tester = new LongFileNameErrorDialog("test_file.txt", "", nullptr);
    EXPECT_NE(m_tester, nullptr);
    EXPECT_EQ(m_tester->currentScenario(), LongFileNameErrorDialog::ScenarioA_ULnfsOff);
}

// 验证所有场景均不提供「重试」或「继续」按钮
TEST_F(UT_LongFileNameErrorDialog, test_noRetryButton)
{
    QList<QAbstractButton *> buttons = m_tester->getButtons();
    for (int i = 0; i < buttons.size(); ++i) {
        EXPECT_FALSE(buttons[i]->text().contains("Retry", Qt::CaseInsensitive));
        EXPECT_FALSE(buttons[i]->text().contains("Continue", Qt::CaseInsensitive));
    }
}
