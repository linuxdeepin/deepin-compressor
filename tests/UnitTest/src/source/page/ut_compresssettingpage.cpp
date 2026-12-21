// Copyright (C) 2019 ~ 2020 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "compresssettingpage.h"
#include "customwidget.h"
#include "ut_commonstub.h"

#include "gtest/src/stub.h"

#include <DPaletteHelper>

#include <gtest/gtest.h>
#include <QTest>
#include <QAction>
#include <QSignalSpy>
#include <QVariant>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QFile>
#include "uistruct.h"

Q_DECLARE_METATYPE(QList<CompressParameter>)

bool g_checkFileNameVaild_result = false;
bool g_checkCompressOptionValid_result = false;
/*******************************函数打桩************************************/
// 对CompressSettingPage的setDefaultName进行打桩
void setDefaultName_stub(QString name)
{
    Q_UNUSED(name)
    return;
}

// 对CompressSettingPage的showWarningDialog进行打桩
void showWarningDialog_stub(const QString &msg, const QString &strToolTip)
{
    Q_UNUSED(msg)
    Q_UNUSED(strToolTip)
    return;
}

// 对CompressSettingPage的checkFileNameVaild进行打桩
bool checkFileNameVaild_stub(const QString strText)
{
    Q_UNUSED(strText)
    return g_checkFileNameVaild_result;
}

// 对CompressSettingPage的checkCompressOptionValid进行打桩
bool checkCompressOptionValid_stub()
{
    return g_checkCompressOptionValid_result;
}
/*******************************函数打桩************************************/


// 测试TypeLabel
class UT_TypeLabel : public ::testing::Test
{
public:
    UT_TypeLabel(): m_tester(nullptr) {}

public:
    virtual void SetUp()
    {
        m_tester = new TypeLabel;
    }

    virtual void TearDown()
    {
        delete m_tester;
    }

protected:
    TypeLabel *m_tester;
};

TEST_F(UT_TypeLabel, initTest)
{

}

TEST_F(UT_TypeLabel, test_mousePressEvent)
{
    QTest::mousePress(m_tester, Qt::LeftButton);
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    QMouseEvent *event = new QMouseEvent(QEvent::MouseButtonPress, QPointF(50, 50), QPointF(50, 50), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
#else
    QMouseEvent *event = new QMouseEvent(QEvent::MouseButtonPress, QPointF(50, 50), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
#endif
    m_tester->mousePressEvent(event);
    delete event;
}


// 测试TypeLabel
class UT_CompressSettingPage : public ::testing::Test
{
public:
    UT_CompressSettingPage(): m_tester(nullptr) {}

public:
    virtual void SetUp()
    {
        m_tester = new CompressSettingPage;
        m_tester->disconnect();
    }

    virtual void TearDown()
    {
        delete m_tester;
    }

protected:
    CompressSettingPage *m_tester;
};

TEST_F(UT_CompressSettingPage, initTest)
{

}

TEST_F(UT_CompressSettingPage, test_setFileSize_001)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_path(stub, "");
    QFileInfoStub::stub_QFileInfo_fileName(stub, "");
    QFileInfoStub::stub_QFileInfo_completeBaseName(stub, "");
    QFileInfoStub::stub_QFileInfo_isDir(stub, true);
    stub.set(ADDR(CompressSettingPage, setDefaultName), setDefaultName_stub);

    QStringList listFiles;
    m_tester->setFileSize(listFiles, 0);
}

TEST_F(UT_CompressSettingPage, test_setFileSize_002)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_path(stub, "path");
    QFileInfoStub::stub_QFileInfo_fileName(stub, "path");
    QFileInfoStub::stub_QFileInfo_completeBaseName(stub, "path");
    QFileInfoStub::stub_QFileInfo_isDir(stub, true);
    stub.set(ADDR(CompressSettingPage, setDefaultName), setDefaultName_stub);

    QStringList listFiles = QStringList() << "path/";
    m_tester->setFileSize(listFiles, 0);
    EXPECT_EQ(m_tester->m_pSavePathEdt->text(), "path");
}

TEST_F(UT_CompressSettingPage, test_setFileSize_003)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_path(stub, "1");
    QFileInfoStub::stub_QFileInfo_fileName(stub, "1.txt");
    QFileInfoStub::stub_QFileInfo_completeBaseName(stub, "1/1.txt");
    QFileInfoStub::stub_QFileInfo_isDir(stub, true);
    stub.set(ADDR(CompressSettingPage, setDefaultName), setDefaultName_stub);

    QStringList listFiles = QStringList() << "1/1.txt";
    m_tester->setFileSize(listFiles, 0);
    EXPECT_EQ(m_tester->m_pSavePathEdt->text(), "1");
}

TEST_F(UT_CompressSettingPage, test_setFileSize_004)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_path(stub, "1");
    QFileInfoStub::stub_QFileInfo_fileName(stub, "1.txt");
    QFileInfoStub::stub_QFileInfo_completeBaseName(stub, "1/1.txt");
    QFileInfoStub::stub_QFileInfo_isDir(stub, true);
    stub.set(ADDR(CompressSettingPage, setDefaultName), setDefaultName_stub);

    QStringList listFiles = QStringList() << "1/1.txt" << "2/2.txt";
    m_tester->setFileSize(listFiles, 0);
    EXPECT_EQ(m_tester->m_pSavePathEdt->text(), "1");
}

TEST_F(UT_CompressSettingPage, test_refreshMenu)
{
    Stub stub;
    PluginManagerStub::stub_PluginManager_supportedWriteMimeTypes(stub);

    m_tester->refreshMenu();
    EXPECT_EQ(m_tester->m_listSupportedMimeTypes.isEmpty(), false);
}

TEST_F(UT_CompressSettingPage, test_getClickLbl)
{
    EXPECT_EQ(m_tester->getClickLbl(), m_tester->m_pClickLbl);
}

TEST_F(UT_CompressSettingPage, test_getCompressBtn)
{
    EXPECT_EQ(m_tester->getCompressBtn(), m_tester->m_pCompressBtn);
}

TEST_F(UT_CompressSettingPage, test_getComment_001)
{
    m_tester->m_pCommentEdt->setPlainText("hhh");
    m_tester->m_pCommentEdt->setEnabled(true);
    EXPECT_EQ(m_tester->getComment(), "hhh");
}

TEST_F(UT_CompressSettingPage, test_getComment_002)
{
    m_tester->m_pCommentEdt->setPlainText("hhh");
    m_tester->m_pCommentEdt->setEnabled(false);
    EXPECT_EQ(m_tester->getComment().isEmpty(), true);
}

TEST_F(UT_CompressSettingPage, test_getComment_003)
{
    EXPECT_EQ(m_tester->getComment().isEmpty(), true);
}

TEST_F(UT_CompressSettingPage, test_setTypeImage)
{
    EXPECT_EQ(m_tester->checkFileNameVaild("1.zip"), true);
}

TEST_F(UT_CompressSettingPage, test_checkFileNameVaild_001)
{
    EXPECT_EQ(m_tester->checkFileNameVaild(""), false);
}

TEST_F(UT_CompressSettingPage, test_checkFileNameVaild_002)
{
    EXPECT_EQ(m_tester->checkFileNameVaild("hdfjshfjksdhfkjshaflkashdfkjshfdksjdhfjhsadfrsahfsjahfdhsakjdfhsadifhasdhfasjkdhfjksadfhkjsadfhjksadhfkjsadhfjksadhfosdhfkjsadhfkjsadhfjklashdfkjsadhfkjasdhfkjasdhfkjlsahdfjksadhofusadkjfhhdfjshfjksdhfkjshaflkashdfkjshfdksjdhfjhsadfrsahfsjahfdhsakjdfhsadifhasdhfa.zip"), false);
}

TEST_F(UT_CompressSettingPage, test_checkFileNameVaild_h003)
{
    EXPECT_EQ(m_tester->checkFileNameVaild("1/1.zip"), false);
}

TEST_F(UT_CompressSettingPage, test_setEncryptedEnabled)
{
    m_tester->setEncryptedEnabled(false);
    EXPECT_EQ(m_tester->m_pPasswordEdt->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_setListEncryptionEnabled)
{
    m_tester->setListEncryptionEnabled(false);
    EXPECT_EQ(m_tester->m_pListEncryptionLbl->isEnabled(), false);
    EXPECT_EQ(m_tester->m_pListEncryptionBtn->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_setSplitEnabled_001)
{
    m_tester->setSplitEnabled(false);
    EXPECT_EQ(m_tester->m_pSplitValueEdt->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_setSplitEnabled_002)
{
    m_tester->m_pSplitCkb->setCheckState(Qt::Checked);
    m_tester->setSplitEnabled(true);
    EXPECT_EQ(m_tester->m_pSplitValueEdt->isEnabled(), true);
}

TEST_F(UT_CompressSettingPage, test_refreshCompressLevel_001)
{
    m_tester->refreshCompressLevel("tar");
    EXPECT_EQ(m_tester->m_pCompressLevelLbl->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_refreshCompressLevel_002)
{
    m_tester->refreshCompressLevel("tar.Z");
    EXPECT_EQ(m_tester->m_pCompressLevelLbl->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_refreshCompressLevel_003)
{
    m_tester->refreshCompressLevel("zip");
    EXPECT_EQ(m_tester->m_pCompressLevelLbl->isEnabled(), true);
}

TEST_F(UT_CompressSettingPage, test_setCommentEnabled)
{
    m_tester->m_pCommentEdt->setPlainText("aaa");
    m_tester->setCommentEnabled(false);
    EXPECT_EQ(m_tester->m_pCommentEdt->toPlainText().isEmpty(), true);
}

TEST_F(UT_CompressSettingPage, test_checkCompressOptionValid_001)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isWritable(stub, true);
    QFileInfoStub::stub_QFileInfo_isExecutable(stub, true);

    m_tester->m_pFileNameEdt->setText("1");
    m_tester->m_pSavePathEdt->setText("1/");
    m_tester->m_pSplitCkb->setChecked(false);
    EXPECT_EQ(m_tester->checkCompressOptionValid(), true);
}

TEST_F(UT_CompressSettingPage, test_checkCompressOptionValid_002)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);

    m_tester->m_pFileNameEdt->setText("");
    EXPECT_EQ(m_tester->checkCompressOptionValid(), false);
}

TEST_F(UT_CompressSettingPage, test_checkCompressOptionValid_003)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);

    m_tester->m_pFileNameEdt->setText("1");
    m_tester->m_pSavePathEdt->setText(" ");
    EXPECT_EQ(m_tester->checkCompressOptionValid(), false);
}

TEST_F(UT_CompressSettingPage, test_checkCompressOptionValid_004)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, false);

    m_tester->m_pFileNameEdt->setText("1");
    m_tester->m_pSavePathEdt->setText("1/");
    EXPECT_EQ(m_tester->checkCompressOptionValid(), false);
}

TEST_F(UT_CompressSettingPage, test_checkCompressOptionValid_005)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isWritable(stub, false);
    QFileInfoStub::stub_QFileInfo_isExecutable(stub, true);

    m_tester->m_pFileNameEdt->setText("1");
    m_tester->m_pSavePathEdt->setText("1/");
    EXPECT_EQ(m_tester->checkCompressOptionValid(), false);
}

TEST_F(UT_CompressSettingPage, test_checkCompressOptionValid_006)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isWritable(stub, true);
    QFileInfoStub::stub_QFileInfo_isExecutable(stub, true);

    m_tester->m_pFileNameEdt->setText("1");
    m_tester->m_pSavePathEdt->setText("1/");
    m_tester->m_pSplitCkb->setChecked(true);
    m_tester->m_pSplitValueEdt->setValue(0.000000000000001);
    m_tester->m_strMimeType = "7z";
    EXPECT_EQ(m_tester->checkCompressOptionValid(), false);
}

TEST_F(UT_CompressSettingPage, test_checkFile_001)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);

    EXPECT_EQ(m_tester->checkFile(""), true);
}

TEST_F(UT_CompressSettingPage, test_checkFile_002)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, false);
    QFileInfoStub::stub_QFileInfo_isSymLink(stub, true);

    EXPECT_EQ(m_tester->checkFile(""), false);
}

TEST_F(UT_CompressSettingPage, test_checkFile_003)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, false);
    QFileInfoStub::stub_QFileInfo_isSymLink(stub, false);

    EXPECT_EQ(m_tester->checkFile(""), false);
}

TEST_F(UT_CompressSettingPage, test_checkFile_004)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, false);

    EXPECT_EQ(m_tester->checkFile(""), false);
}

TEST_F(UT_CompressSettingPage, test_checkFile_005)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    QFileInfoStub::stub_QFileInfo_exists(stub, true);
    QFileInfoStub::stub_QFileInfo_isReadable(stub, true);
    QFileInfoStub::stub_QFileInfo_isDir(stub, true);

    EXPECT_EQ(m_tester->checkFile(""), true);
}

TEST_F(UT_CompressSettingPage, test_showWarningDialog)
{
    Stub stub;
    CustomDialogStub::stub_TipDialog_showDialog(stub, 0);
    EXPECT_EQ(m_tester->showWarningDialog("", ""), 0);
}

TEST_F(UT_CompressSettingPage, test_setDefaultName)
{
    m_tester->setDefaultName("/home");
    EXPECT_EQ(m_tester->m_pFileNameEdt->lineEdit()->text(), "/home");
}

TEST_F(UT_CompressSettingPage, test_slotTypeChanged_001)
{
    QAction *pAction = new QAction(m_tester);
    pAction->setText("tar.7z");
    m_tester->slotTypeChanged(pAction);
    EXPECT_EQ(m_tester->m_pCommentLbl->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_slotTypeChanged_002)
{
    QAction *pAction = new QAction(m_tester);
    pAction->setText("7z");
    m_tester->slotTypeChanged(pAction);
    EXPECT_EQ(m_tester->m_pCommentLbl->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_slotTypeChanged_003)
{
    QAction *pAction = new QAction(m_tester);
    pAction->setText("zip");
    m_tester->slotTypeChanged(pAction);
    EXPECT_EQ(m_tester->m_pSplitCkb->isEnabled(), true);
}

TEST_F(UT_CompressSettingPage, test_slotTypeChanged_004)
{
    QAction *pAction = new QAction(m_tester);
    pAction->setText("tar");
    m_tester->slotTypeChanged(pAction);
    EXPECT_EQ(m_tester->m_pCommentLbl->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_slotTypeChanged_005)
{
    m_tester->m_strMimeType = "123";
    m_tester->slotTypeChanged(nullptr);
    EXPECT_EQ(m_tester->m_strMimeType, "123");
}

TEST_F(UT_CompressSettingPage, test_slotFileNameChanged_001)
{
    m_tester->m_pFileNameEdt->setText("");
    m_tester->slotRefreshFileNameEdit();
    EXPECT_EQ(m_tester->m_pFileNameEdt->text(), "");
    DPalette plt = DPaletteHelper::instance()->palette(m_tester->m_pFileNameEdt);
    EXPECT_EQ(plt.brush(DPalette::Text).color(), plt.color(DPalette::WindowText));
}

TEST_F(UT_CompressSettingPage, test_slotFileNameChanged_002)
{
    g_checkFileNameVaild_result = false;
    Stub stub;
    stub.set(ADDR(CompressSettingPage, checkFileNameVaild), checkFileNameVaild_stub);
    m_tester->m_pFileNameEdt->setText("hh");
    m_tester->slotRefreshFileNameEdit();
    DPalette plt = DPaletteHelper::instance()->palette(m_tester->m_pFileNameEdt);
    EXPECT_EQ(plt.brush(DPalette::Text).color(), plt.color(DPalette::TextWarning));
}

TEST_F(UT_CompressSettingPage, test_slotFileNameChanged_003)
{
    g_checkFileNameVaild_result = true;
    Stub stub;
    stub.set(ADDR(CompressSettingPage, checkFileNameVaild), checkFileNameVaild_stub);
    m_tester->m_pFileNameEdt->setText("hh");
    m_tester->slotRefreshFileNameEdit();
    DPalette plt = DPaletteHelper::instance()->palette(m_tester->m_pFileNameEdt);
    EXPECT_EQ(plt.brush(DPalette::Text).color(), plt.color(DPalette::WindowText));
}

TEST_F(UT_CompressSettingPage, test_slotAdvancedEnabled_001)
{
    m_tester->m_pSplitValueEdt->setValue(1.0);
    m_tester->slotAdvancedEnabled(true);
    EXPECT_EQ(m_tester->m_pSplitValueEdt->value(), 1.0);
}

TEST_F(UT_CompressSettingPage, test_slotAdvancedEnabled_002)
{
    m_tester->m_pSplitValueEdt->setValue(1.0);
    m_tester->slotAdvancedEnabled(false);
    EXPECT_EQ(m_tester->m_pSplitValueEdt->value(), 0.0);
}

TEST_F(UT_CompressSettingPage, test_slotSplitEdtEnabled_003)
{
    m_tester->m_pSplitCkb->setChecked(false);
    m_tester->m_pSplitValueEdt->setValue(1.0);
    m_tester->slotSplitEdtEnabled();
    EXPECT_EQ(m_tester->m_pSplitValueEdt->value(), 0.0);
}

TEST_F(UT_CompressSettingPage, test_slotSplitEdtEnabled_004)
{
    m_tester->m_pSplitCkb->setChecked(true);
    m_tester->m_strMimeType = "zip";
    m_tester->slotSplitEdtEnabled();
    EXPECT_EQ(m_tester->m_pCommentEdt->isEnabled(), false);
}

TEST_F(UT_CompressSettingPage, test_slotCompressClicked_001)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);

    m_tester->m_pCompressTypeLbl->setText("zip");
    m_tester->m_pFileNameEdt->setText("1");
    m_tester->m_pSavePathEdt->setText("/home");
    m_tester->m_listFiles << "/home/1.zip";
    m_tester->slotCompressClicked();
}

TEST_F(UT_CompressSettingPage, test_slotCompressClicked_002)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    stub.set(ADDR(CompressSettingPage, checkCompressOptionValid), checkCompressOptionValid_stub);
    g_checkCompressOptionValid_result = false;
    m_tester->slotCompressClicked();
}

TEST_F(UT_CompressSettingPage, testslotCompressClicked_003)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    stub.set(ADDR(CompressSettingPage, checkCompressOptionValid), checkCompressOptionValid_stub);
    g_checkCompressOptionValid_result = true;
    m_tester->m_pCompressTypeLbl->setText("tar");
    m_tester->slotCompressClicked();
}

TEST_F(UT_CompressSettingPage, testslotCompressClicked_004)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    stub.set(ADDR(CompressSettingPage, checkCompressOptionValid), checkCompressOptionValid_stub);
    g_checkCompressOptionValid_result = true;
    m_tester->m_pCompressTypeLbl->setText("zip");
    m_tester->slotCompressClicked();
}

TEST_F(UT_CompressSettingPage, testslotCompressClicked_005)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    stub.set(ADDR(CompressSettingPage, checkCompressOptionValid), checkCompressOptionValid_stub);
    CustomDialogStub::stub_SimpleQueryDialog_showDialog(stub, 1);
    QFileStub::stub_QFile_remove(stub, true);
    g_checkCompressOptionValid_result = true;
    m_tester->m_pCompressTypeLbl->setText("zip");
    m_tester->slotCompressClicked();
}

TEST_F(UT_CompressSettingPage, testslotCompressClicked_006)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    stub.set(ADDR(CompressSettingPage, checkCompressOptionValid), checkCompressOptionValid_stub);
    CustomDialogStub::stub_SimpleQueryDialog_showDialog(stub, 0);
    QFileStub::stub_QFile_remove(stub, false);
    g_checkCompressOptionValid_result = true;
    m_tester->m_pCompressTypeLbl->setText("zip");
    m_tester->slotCompressClicked();
}

TEST_F(UT_CompressSettingPage, test_slotCommentTextChanged)
{
    QString str;
    QString strTemp;
    for (int i = 0; i < 10001; ++i) {
        str += "1";
        if (i < 10000)
            strTemp += "1";
    }
    m_tester->m_pCommentEdt->setPlainText(str);
    m_tester->slotCommentTextChanged();
    EXPECT_EQ(m_tester->m_pCommentEdt->toPlainText(), strTemp);
}

TEST_F(UT_CompressSettingPage, test_slotPasswordChanged)
{
    m_tester->m_pPasswordEdt->setText("123《》");
    m_tester->slotPasswordChanged();
    EXPECT_EQ(m_tester->m_pPasswordEdt->lineEdit()->text(), "123");
}

TEST_F(UT_CompressSettingPage, test_slotEchoModeChanged)
{
    m_tester->slotEchoModeChanged(false);
    EXPECT_EQ(m_tester->m_pPasswordEdt->lineEdit()->testAttribute(Qt::WA_InputMethodEnabled), false);
}

static int g_separateMetaType = qRegisterMetaType<QList<CompressParameter>>("QList<CompressParameter>");

// ============ 分别创建压缩包开关 UT ============

// AC-1: 单文件时开关隐藏
TEST_F(UT_CompressSettingPage, test_SeparateCompress_SingleFile_Hidden)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_path(stub, "/tmp");
    QFileInfoStub::stub_QFileInfo_fileName(stub, "test.txt");
    QFileInfoStub::stub_QFileInfo_completeBaseName(stub, "test");
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    stub.set(ADDR(CompressSettingPage, setDefaultName), setDefaultName_stub);

    QStringList listFiles;
    listFiles << "/tmp/test.txt";
    m_tester->setFileSize(listFiles, 100);

    EXPECT_EQ(m_tester->m_pSeparateCompressBtn->isHidden(), true);
    EXPECT_EQ(m_tester->m_pSeparateCompressLbl->isHidden(), true);
}

// AC-1: 多文件时开关可见且默认关闭
TEST_F(UT_CompressSettingPage, test_SeparateCompress_MultiFile_VisibleAndUnchecked)
{
    Stub stub;
    QFileInfoStub::stub_QFileInfo_path(stub, "/tmp");
    QFileInfoStub::stub_QFileInfo_fileName(stub, "a.txt");
    QFileInfoStub::stub_QFileInfo_completeBaseName(stub, "a");
    QFileInfoStub::stub_QFileInfo_isDir(stub, false);
    stub.set(ADDR(CompressSettingPage, setDefaultName), setDefaultName_stub);

    QStringList listFiles;
    listFiles << "/tmp/a.txt" << "/tmp/b.txt";
    m_tester->setFileSize(listFiles, 200);

    EXPECT_EQ(m_tester->m_pSeparateCompressBtn->isHidden(), false);
    EXPECT_EQ(m_tester->m_pSeparateCompressLbl->isHidden(), false);
    EXPECT_EQ(m_tester->m_pSeparateCompressBtn->isChecked(), false);
}

// AC-2: 开关打开时文件名输入框置灰，关闭时恢复
TEST_F(UT_CompressSettingPage, test_SeparateCompress_Toggle_DisableFileName)
{
    // 开关打开 → 文件名输入框禁用
    m_tester->slotSeparateCompressToggled(true);
    EXPECT_EQ(m_tester->m_pFileNameEdt->isEnabled(), false);

    // 开关关闭 → 文件名输入框恢复可用
    Stub stub;
    stub.set(ADDR(CompressSettingPage, setDefaultName), setDefaultName_stub);
    m_tester->slotSeparateCompressToggled(false);
    EXPECT_EQ(m_tester->m_pFileNameEdt->isEnabled(), true);
}

// AC-3: 开关开启 + 多文件点击压缩，验证 signalSeparateCompressClicked 发出且参数正确
// 不桩化 checkCompressOptionValid：验证分别压缩分支在文件名校验之前执行（Bug #1 回归）
TEST_F(UT_CompressSettingPage, test_SeparateCompress_Click_EmitsSignal)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);

    // 设置多文件
    m_tester->m_listFiles = QStringList() << "/tmp/file1.txt" << "/tmp/file2.txt";

    // 设置压缩格式和路径
    m_tester->m_pCompressTypeLbl->setText("zip");
    m_tester->m_strMimeType = "application/zip";
    m_tester->m_pSavePathEdt->setText("/tmp");

    // 开启分别创建压缩包开关（文件名输入框被置空）
    m_tester->m_pSeparateCompressBtn->setChecked(true);
    m_tester->m_pSeparateCompressBtn->setVisible(true);

    // 监听信号
    QSignalSpy spy(m_tester, SIGNAL(signalSeparateCompressClicked(QList<CompressParameter>)));
    m_tester->slotCompressClicked();

    // 验证信号已发出（即使文件名为空，分别压缩分支应在 checkCompressOptionValid 之前执行）
    EXPECT_EQ(spy.count(), 1);

    // 验证参数列表
    QList<CompressParameter> listParams = qvariant_cast<QList<CompressParameter>>(spy.takeFirst().at(0));
    EXPECT_EQ(listParams.count(), 2);

    // 验证每个参数的 strArchiveName 为源文件原名 + 格式后缀
    EXPECT_EQ(listParams[0].strArchiveName, QString("file1.zip"));
    EXPECT_EQ(listParams[1].strArchiveName, QString("file2.zip"));

    // 验证每个参数只包含一个源文件
    EXPECT_EQ(listParams[0].listCompressFiles.count(), 1);
    EXPECT_EQ(listParams[1].listCompressFiles.count(), 1);
    EXPECT_EQ(listParams[0].listCompressFiles.first(), QString("/tmp/file1.txt"));
    EXPECT_EQ(listParams[1].listCompressFiles.first(), QString("/tmp/file2.txt"));
}

// Bug #5 回归：验证每个参数的 qSize 为单个文件大小，而非所有文件总大小
TEST_F(UT_CompressSettingPage, test_SeparateCompress_PerFileSize)
{
    // 创建临时文件以获取真实文件大小
    QTemporaryDir tmpDir;
    ASSERT_TRUE(tmpDir.isValid());
    QString file1Path = tmpDir.path() + "/file1.txt";
    QString file2Path = tmpDir.path() + "/file2.txt";
    {
        QFile f1(file1Path);
        ASSERT_TRUE(f1.open(QIODevice::WriteOnly));
        f1.write(QByteArray(100, 'x'));
        f1.close();
    }
    {
        QFile f2(file2Path);
        ASSERT_TRUE(f2.open(QIODevice::WriteOnly));
        f2.write(QByteArray(200, 'y'));
        f2.close();
    }
    qint64 size1 = QFileInfo(file1Path).size();
    qint64 size2 = QFileInfo(file2Path).size();

    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);

    m_tester->m_listFiles = QStringList() << file1Path << file2Path;
    m_tester->m_pCompressTypeLbl->setText("zip");
    m_tester->m_strMimeType = "application/zip";
    m_tester->m_pSavePathEdt->setText(tmpDir.path());

    m_tester->m_pSeparateCompressBtn->setChecked(true);
    m_tester->m_pSeparateCompressBtn->setVisible(true);

    QSignalSpy spy(m_tester, SIGNAL(signalSeparateCompressClicked(QList<CompressParameter>)));
    m_tester->slotCompressClicked();

    ASSERT_EQ(spy.count(), 1);
    QList<CompressParameter> listParams = qvariant_cast<QList<CompressParameter>>(spy.takeFirst().at(0));
    ASSERT_EQ(listParams.count(), 2);

    // 验证每个参数的 qSize 为对应单文件大小，而非总大小
    EXPECT_EQ(listParams[0].qSize, size1);
    EXPECT_EQ(listParams[1].qSize, size2);
}

// AC-3: 开关关闭时点击压缩走原有信号 signalCompressClicked
TEST_F(UT_CompressSettingPage, test_SeparateCompress_Off_EmitsOriginalSignal)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);
    stub.set(ADDR(CompressSettingPage, checkCompressOptionValid), checkCompressOptionValid_stub);
    g_checkCompressOptionValid_result = true;

    m_tester->m_listFiles = QStringList() << "/tmp/file1.txt" << "/tmp/file2.txt";
    m_tester->m_pCompressTypeLbl->setText("zip");
    m_tester->m_strMimeType = "application/zip";
    m_tester->m_pSavePathEdt->setText("/tmp");
    m_tester->m_pFileNameEdt->setText("archive");

    // 确保开关关闭
    m_tester->m_pSeparateCompressBtn->setChecked(false);

    QSignalSpy spySeparate(m_tester, SIGNAL(signalSeparateCompressClicked(QList<CompressParameter>)));
    QSignalSpy spyOriginal(m_tester, SIGNAL(signalCompressClicked(QVariant)));

    m_tester->slotCompressClicked();

    EXPECT_EQ(spySeparate.count(), 0);
    EXPECT_EQ(spyOriginal.count(), 1);
}

// AC-3: 验证分别压缩参数中的压缩格式和保存路径一致
TEST_F(UT_CompressSettingPage, test_SeparateCompress_ArchiveName_Format)
{
    Stub stub;
    stub.set(ADDR(CompressSettingPage, showWarningDialog), showWarningDialog_stub);

    m_tester->m_listFiles = QStringList() << "/tmp/doc1.txt" << "/tmp/doc2.txt";
    m_tester->m_pCompressTypeLbl->setText("7z");
    m_tester->m_strMimeType = "application/x-7z-compressed";
    m_tester->m_pSavePathEdt->setText("/home/user");

    m_tester->m_pSeparateCompressBtn->setChecked(true);
    m_tester->m_pSeparateCompressBtn->setVisible(true);

    QSignalSpy spy(m_tester, SIGNAL(signalSeparateCompressClicked(QList<CompressParameter>)));
    m_tester->slotCompressClicked();

    EXPECT_EQ(spy.count(), 1);
    QList<CompressParameter> listParams = qvariant_cast<QList<CompressParameter>>(spy.takeFirst().at(0));
    EXPECT_EQ(listParams.count(), 2);

    // 验证格式和路径
    for (const auto &param : listParams) {
        EXPECT_TRUE(param.strArchiveName.endsWith(".7z"));
        EXPECT_EQ(param.strTargetPath, QString("/home/user"));
        EXPECT_EQ(param.strMimeType, QString("application/x-7z-compressed"));
    }
}
