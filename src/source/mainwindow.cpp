// Copyright (C) 2019-2026 ~ 2026 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mainwindow.h"
#include "common/dbusadpator.h"
#include "loadingpage.h"
#include "homepage.h"
#include "compresspage.h"
#include "compresssettingpage.h"
#include "uncompresspage.h"
#include "progresspage.h"
#include "successpage.h"
#include "failurepage.h"
#include "pluginmanager.h"
#include "settingdialog.h"
#include "archivemanager.h"
#include "batchjob.h"
#include "DebugTimeManager.h"
#include "popupdialog.h"
#include "progressdialog.h"
#include "datamanager.h"
#include "ddesktopservicesthread.h"
#include "openFileWatcher.h"
#include "mimetypes.h"
#include "customwidget.h"
#include "treeheaderview.h"
#include "compressview.h"
#include "uncompressview.h"
#include "uitools.h"
#include "calculatesizethread.h"
#include "eventlogutils.h"
#include "qtcompat.h"
#include "common/ddlog.h"

#include <DFileDialog>
#include <DTitlebar>
#include <DWindowCloseButton>
#include <DWindowOptionButton>
#include <DArrowLineDrawer>
#include <DFontSizeManager>
#include <denhancedwidget.h>
#include <DSysInfo>
#ifdef DTKCORE_CLASS_DConfigFile
#include <DConfig>
DCORE_USE_NAMESPACE
#endif

#include <QStackedWidget>
#include <QKeyEvent>
#include <QSettings>
#include <QDebug>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrent>
#include <QScreen>
#include <QFormLayout>
#include <QShortcut>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QUuid>
#include <QRegularExpression>
#include <QSet>
#include <QHash>

static QMutex mutex; // 静态全局变量只在定义该变量的源文件内有效
#define FILE_TRUNCATION_LENGTH 70

namespace {

QStringList uniqueFilesByAbsolutePath(const QStringList &listFiles)
{
    QStringList listUniqueFiles;
    QSet<QString> setSeen;
    for (const QString &strFile : listFiles) {
        const QString strKey = QFileInfo(strFile).absoluteFilePath();
        if (setSeen.contains(strKey)) {
            continue;
        }
        setSeen.insert(strKey);
        listUniqueFiles << strFile;
    }
    return listUniqueFiles;
}

QString normalizedPathForCompare(const QString &strPath)
{
    const QFileInfo info(strPath);
    const QString strCanonical = info.canonicalFilePath();
    if (!strCanonical.isEmpty()) {
        return strCanonical;
    }
    const QFileInfo parentInfo(info.absolutePath());
    const QString strCanonicalParent = parentInfo.canonicalFilePath();
    if (!strCanonicalParent.isEmpty()) {
        return QDir::cleanPath(strCanonicalParent + QDir::separator() + info.fileName());
    }
    return QDir::cleanPath(info.absoluteFilePath());
}

bool isPathInsideDirectory(const QString &strPath, const QString &strDir)
{
    const QString strNormPath = normalizedPathForCompare(strPath);
    const QString strNormDir = normalizedPathForCompare(strDir);
    if (strNormDir.isEmpty()) {
        return false;
    }
    const QString strPrefix = (strNormDir == QDir::separator())
            ? strNormDir
            : strNormDir + QDir::separator();
    return strNormPath.startsWith(strPrefix, Qt::CaseSensitive);
}

QString stripKnownArchiveSuffix(const QString &strFileName)
{
    static const QStringList listSuffixes = {
        ".tar.gz", ".tar.bz2", ".tar.7z", ".tar.lzo", ".tar.Z", ".tar",
        ".7z", ".zip"
    };
    for (const QString &strSuffix : listSuffixes) {
        if (strFileName.endsWith(strSuffix, Qt::CaseInsensitive)
                && strFileName.length() > strSuffix.length()) {
            return strFileName.left(strFileName.length() - strSuffix.length());
        }
    }
    return QString();
}

QString archiveSuffixFromName(const QString &strArchiveName)
{
    static const QStringList listMultiSuffixes = {
        ".tar.gz", ".tar.bz2", ".tar.7z", ".tar.lzo", ".tar.Z", ".tar",
        ".7z", ".zip"
    };
    for (const QString &strSuffix : listMultiSuffixes) {
        if (strArchiveName.endsWith(strSuffix, Qt::CaseInsensitive)) {
            return strSuffix;
        }
    }
    return "." + QFileInfo(strArchiveName).completeSuffix();
}

bool copyDirectoryRecursively(const QString &sourcePath, const QString &targetPath)
{
    // 源路径必须是非符号链接的真实目录，避免跟随链接越界复制外部目录树
    const QFileInfo sourceInfo(QDir::cleanPath(sourcePath));
    if (sourceInfo.isSymLink() || !sourceInfo.isDir()) {
        return false;
    }

    QDir sourceDir(sourcePath);
    if (!sourceDir.exists()) {
        return false;
    }

    if (!QDir().mkpath(targetPath)) {
        return false;
    }

    const QFileInfoList entries = sourceDir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllDirs | QDir::Files | QDir::Hidden | QDir::System);
    for (const QFileInfo &info : entries) {
        const QString srcFilePath = info.absoluteFilePath();
        const QString dstFilePath = targetPath + QDir::separator() + info.fileName();
        if (info.isSymLink()) {
            // 符号链接不递归复制（会越出所选根目录或形成环路），仅重建链接条目
            const QString strLinkTarget = info.symLinkTarget();
            QFile::remove(dstFilePath);
            if (strLinkTarget.isEmpty() || !QFile::link(strLinkTarget, dstFilePath)) {
                qCWarning(appLog) << "Failed to recreate symlink for:" << srcFilePath;
                return false;
            }
            continue;
        }
        if (info.isDir()) {
            if (!copyDirectoryRecursively(srcFilePath, dstFilePath)) {
                return false;
            }
        } else {
            QFile::remove(dstFilePath);
            if (!QFile::copy(srcFilePath, dstFilePath)) {
                return false;
            }
        }
    }

    return true;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : DMainWindow(parent)
    , m_strProcessID(QString::number(QCoreApplication::applicationPid()))   // 获取应用进程号
{
    qCDebug(appLog) << "MainWindow constructor started";
    setWindowTitle(tr("Archive Manager"));

    // 先构建初始界面
    qCDebug(appLog) << "Creating main UI components";
    m_pMainWidget = new QStackedWidget(this);  // 中心面板
    m_pHomePage = new HomePage(this);            // 首页
    m_pMainWidget->addWidget(m_pHomePage);
    setCentralWidget(m_pMainWidget);    // 设置中心面板
    m_pMainWidget->setCurrentIndex(0);
    qCDebug(appLog) << "Main UI components created";

    // Initialize DBus interface
    qCDebug(appLog) << "Initializing DBus interface";
    // m_compressorInterface = new ApplicationAdaptor(qApp);
    // m_compressorInterface->setMainWindow(this);
    qCDebug(appLog) << "DBus interface initialized";

#if QT_VERSION < QT_VERSION_CHECK(6 ,0, 0)
    qCDebug(appLog) << "Creating shortcut for Qt5";
    m_openkey = new QShortcut(QKeySequence(Qt::Key_Slash + Qt::CTRL + Qt::SHIFT), this); // Ctrl+Shift+/
#else
    qCDebug(appLog) << "Creating shortcut for Qt6";
    m_openkey = new QShortcut(QKeyCombination(Qt::CTRL | Qt::SHIFT, Qt::Key_Slash), this); // Ctrl+Shift+/
#endif
    m_openkey->setContext(Qt::ApplicationShortcut);

    // 初始化标题栏
    qCDebug(appLog) << "Initializing title bar";
    initTitleBar();
    qCDebug(appLog) << "Initializing application data";
    initData();
    // 开启定时器刷新界面
    m_iInitUITimer = startTimer(500);
    qCDebug(appLog) << "UI refresh timer started with ID:" << m_iInitUITimer;

    qCDebug(appLog) << "Writing startup event log";
    QJsonObject obj{
        {"tid", EventLogUtils::Start},
        {"version", QCoreApplication::applicationVersion()},
        {"mode", 1}
    };
    EventLogUtils::get().writeLogs(obj);
    qCDebug(appLog) << "MainWindow constructor completed";
}

MainWindow::~MainWindow()
{
    qCDebug(appLog) << "MainWindow destructor started";
    // 保存窗口大小状态
    qCDebug(appLog) << "Saving window size configuration";
    saveConfigWinState();

    qCDebug(appLog) << "Destroying ArchiveManager instance";
    ArchiveManager::get_instance()->destory_instance();

    // Clean up DBus interface
    qCDebug(appLog) << "Cleaning up DBus interface";
    // if (m_compressorInterface) {
    //     delete m_compressorInterface;
    //     m_compressorInterface = nullptr;
    // }

    // 清除缓存数据
    qCDebug(appLog) << "Cleaning up temporary files";
    QProcess p;
    QString command = "rm";
    QStringList args;
    args.append("-rf");
    args.append(TEMPPATH + QDir::separator() + m_strProcessID);
    p.execute(command, args);
    p.waitForFinished();

    if (nullptr != m_mywork && m_mywork->isRunning()) {
        qCDebug(appLog) << "Stopping calculate size thread";
        m_mywork->set_thread_stop(true); // 结束计算大小线程
        m_mywork->wait(); //必须等待线程结束
    }

    if (nullptr != m_mywork) {
        qCDebug(appLog) << "Deleting calculate size thread object";
        m_mywork->deleteLater();
        m_mywork = nullptr;
    }
    qCInfo(appLog) << "Application exited normally";
    qCDebug(appLog) << "MainWindow destructor completed";
}

bool MainWindow::checkHerePath(const QString &strPath)
{
    qCDebug(appLog) << "Checking path permissions:" << strPath;
    QFileInfo info(strPath);
    if (!(info.isWritable() && info.isExecutable())) { // 检查一选择保存路径是否有权限
        qCWarning(appLog) << "Path permission denied:" << strPath;
        TipDialog dialog(this);
        // 屏幕居中显示
        moveDialogToCenter(&dialog);
        dialog.showDialog(tr("You do not have permission to save files here, please change and retry"), tr("OK", "button"), DDialog::ButtonNormal);
        return false;
    }

    qCDebug(appLog) << "Path permission granted:" << strPath;
    return true;
}

void MainWindow::initUI()
{
    qCDebug(appLog) << "initUI";
    // 初始化界面
    m_pLoadingPage = new LoadingPage(this);  // 加载界面

    m_pCompressPage = new CompressPage(this);    // 压缩列表界面
    m_pCompressSettingPage = new CompressSettingPage(this);  // 压缩设置界面
    m_pUnCompressPage = new UnCompressPage(this);    // 解压列表界面
    m_pProgressPage = new ProgressPage(this);    // 进度界面
    m_pSuccessPage = new SuccessPage(this);  // 成功界面
    m_pFailurePage = new FailurePage(this);  // 失败界面

    m_pProgressdialog = new ProgressDialog(this); //进度弹窗
    m_commentProgressDialog = new CommentProgressDialog(this); // 更新注释进度弹窗
    m_pSettingDlg = new SettingDialog(this);
    m_pSettingDlg->setMinimumWidth(750);

    // 添加界面至主界面
    m_pMainWidget->addWidget(m_pCompressPage);
    m_pMainWidget->addWidget(m_pCompressSettingPage);
    m_pMainWidget->addWidget(m_pUnCompressPage);
    m_pMainWidget->addWidget(m_pProgressPage);
    m_pMainWidget->addWidget(m_pSuccessPage);
    m_pMainWidget->addWidget(m_pFailurePage);
    m_pMainWidget->addWidget(m_pLoadingPage);

    // 创建打开文件监控
    m_pOpenFileWatcher = new OpenFileWatcher(this);

    // 刷新压缩设置界面格式选项
    m_pCompressSettingPage->refreshMenu();
}

void MainWindow::initTitleBar()
{
    qCDebug(appLog) << "MainWindow::initTitleBar";
    // 创建菜单
    QMenu *menu = new QMenu(this);
    m_pOpenAction = menu->addAction(tr("Open file"), this, &MainWindow::slotChoosefiles);
    menu->addAction(tr("Settings"), this, [ = ] { m_pSettingDlg->exec(); });
    menu->addSeparator();

    // 初始化标题栏菜单
    titlebar()->setMenu(menu);
    titlebar()->setTitle("");

    // 设置应用程序图标
    QIcon icon = QIcon::fromTheme("deepin-compressor");
    titlebar()->setIcon(icon);

    // titlebar widget
    m_pTitleWidget = new TitleWidget(this);
    m_pTitleWidget->setFocusPolicy(Qt::TabFocus);
    this->titlebar()->addWidget(m_pTitleWidget, Qt::AlignLeft);
    setTabOrder(this->titlebar(), m_pTitleWidget);

    m_pTitleWidget->setVisible(false);
    this->titlebar()->setFocusProxy(nullptr);
}

void MainWindow::initData()
{
    qCDebug(appLog) << "Initializing application data";
    // 初始化数据配置
    m_pSettings = new QSettings(QDir(UiTools::getConfigPath()).filePath("config.conf"), QSettings::IniFormat, this);

    if (m_pSettings->value("dir").toString().isEmpty()) {
        qCDebug(appLog) << "Setting default directory path in config";
        m_pSettings->setValue("dir", "");
    }

    qCDebug(appLog) << "Setting window size and minimum size";
    restoreConfigWinState(); // 恢复窗口状态（大小和最大化状态）
    setMinimumSize(620, 300);   // task 16309调整最小大小
    qCDebug(appLog) << "Application data initialized";
}

void MainWindow::initConnections()
{
    qCDebug(appLog) << "Initializing signal-slot connections";
    
    qCDebug(appLog) << "Connecting UI signals";
    connect(DGuiApplicationHelper::instance(), &DGuiApplicationHelper::themeTypeChanged, this, &MainWindow::slotThemeChanged);

    connect(m_pTitleWidget, &TitleWidget::sigTitleClicked, this, &MainWindow::slotTitleBtnClicked);
    connect(m_pTitleWidget, &TitleWidget::sigCommentClicked, this, &MainWindow::slotTitleCommentButtonPressed);
    connect(m_pHomePage, &HomePage::signalFileChoose, this, &MainWindow::slotChoosefiles);
    connect(m_pHomePage, &HomePage::signalDragFiles, this, &MainWindow::slotDragSelectedFiles);
    connect(m_pCompressPage, &CompressPage::signalLevelChanged, this, &MainWindow::slotCompressLevelChanged);
    connect(m_pCompressPage, &CompressPage::signalCompressNextClicked, this, &MainWindow::slotCompressNext);
    connect(m_pCompressPage, &CompressPage::signalFileChoose, this, &MainWindow::slotChoosefiles);
    connect(m_pCompressSettingPage, &CompressSettingPage::signalCompressClicked, this, &MainWindow::slotCompress);
    connect(m_pUnCompressPage, &UnCompressPage::signalUncompress, this, &MainWindow::slotUncompressClicked);
    connect(m_pUnCompressPage, &UnCompressPage::signalExtract2Path, this, &MainWindow::slotExtract2Path);
    connect(m_pUnCompressPage, &UnCompressPage::signalDelFiles, this, &MainWindow::slotDelFiles);
    connect(m_pUnCompressPage, &UnCompressPage::signalRenameFile, this, &MainWindow::slotRenameFile);
    connect(this, &MainWindow::sigRenameFile, m_pUnCompressPage, &UnCompressPage::sigRenameFile);
    connect(m_pUnCompressPage, &UnCompressPage::signalOpenFile, this, &MainWindow::slotOpenFile);
    connect(m_pUnCompressPage, &UnCompressPage::signalAddFiles2Archive, this, &MainWindow::slotAddFiles);
    connect(m_pUnCompressPage, &UnCompressPage::signalFileChoose, this, &MainWindow::slotChoosefiles);
    connect(m_pProgressPage, &ProgressPage::signalPause, this, &MainWindow::slotPause);
    connect(m_pProgressPage, &ProgressPage::signalContinue, this, &MainWindow::slotContinue);
    connect(m_pProgressPage, &ProgressPage::signalCancel, this, &MainWindow::slotCancel);
    connect(m_pProgressdialog, &ProgressDialog::signalPause, this, &MainWindow::slotPause);
    connect(m_pProgressdialog, &ProgressDialog::signalContinue, this, &MainWindow::slotContinue);
    connect(m_pProgressdialog, &ProgressDialog::signalCancel, this, &MainWindow::slotCancel);
    connect(m_pSuccessPage, &SuccessPage::sigBackButtonClicked, this, &MainWindow::slotSuccessReturn);
    connect(m_pSuccessPage, &SuccessPage::signalViewFile, this, &MainWindow::slotSuccessView);
    connect(m_pFailurePage, &FailurePage::sigFailRetry, this, &MainWindow::slotFailureRetry);
    connect(m_pFailurePage, &FailurePage::sigBackButtonClickedOnFail, this, &MainWindow::slotFailureReturn);

    qCDebug(appLog) << "Connecting ArchiveManager signals";
    connect(ArchiveManager::get_instance(), &ArchiveManager::signalJobFinished, this, &MainWindow::slotJobFinished);
    connect(ArchiveManager::get_instance(), &ArchiveManager::signalprogress, this, &MainWindow::slotReceiveProgress);
    connect(ArchiveManager::get_instance(), &ArchiveManager::signalCurFileName, this, &MainWindow::slotReceiveCurFileName);
    connect(ArchiveManager::get_instance(), &ArchiveManager::signalFileWriteErrorName, this, &MainWindow::slotReceiveFileWriteErrorName);
    connect(ArchiveManager::get_instance(), &ArchiveManager::signalCurArchiveName, this, &MainWindow::slotReceiveCurArchiveName);
    connect(ArchiveManager::get_instance(), &ArchiveManager::signalBatchSummary, this, &MainWindow::slotBatchSummary);
    connect(ArchiveManager::get_instance(), &ArchiveManager::signalQuery, this, &MainWindow::slotQuery);

    qCDebug(appLog) << "Connecting file watcher signals";
    connect(m_pOpenFileWatcher, &OpenFileWatcher::fileChanged, this, &MainWindow::slotOpenFileChanged);
    
    //定制需求不显示ctrl+shift+？快捷键菜单
    if(!property(ORDER_JSON).isValid()) {
        qCDebug(appLog) << "Connecting shortcut signals";
        connect(m_openkey, &QShortcut::activated, this, &MainWindow::slotShowShortcutTip);
    }
    
    qCDebug(appLog) << "All signal-slot connections initialized";
}

void MainWindow::refreshPage()
{
    qCInfo(appLog) << "Refreshing page, current page ID:" << m_ePageID;
    switch (m_ePageID) {
    case PI_Home: {
        qCDebug(appLog) << "Switching to Home page";
        resetMainwindow();
        m_pMainWidget->setCurrentIndex(0);
        setTitleButtonStyle(false, false);
        titlebar()->setTitle("");
    }
    break;
    case PI_Compress: {
        qCDebug(appLog) << "Switching to Compress page";
        m_pMainWidget->setCurrentIndex(1);
        setTitleButtonStyle(true, false, DStyle::StandardPixmap::SP_IncreaseElement);
        if (0 == m_iCompressedWatchTimerID) {
            qCDebug(appLog) << "Starting compressed watch timer";
            m_iCompressedWatchTimerID = startTimer(1);
        }

        titlebar()->setTitle(tr("Create New Archive"));
    }
    break;
    case PI_CompressSetting: {
        qCDebug(appLog) << "Switching to Compress Setting page";
        m_pMainWidget->setCurrentIndex(2);
        setTitleButtonStyle(true, false, DStyle::StandardPixmap::SP_ArrowLeave);
        if (0 == m_iCompressedWatchTimerID) {
            qCDebug(appLog) << "Starting compressed watch timer";
            m_iCompressedWatchTimerID = startTimer(1);
        }

        titlebar()->setTitle(tr("Create New Archive"));
    }
    break;
    case PI_UnCompress: {
        qCDebug(appLog) << "Switching to Uncompress page";
        m_pMainWidget->setCurrentIndex(3);
        bool bShowAddBtn = true;
        if(property(ORDER_JSON).isValid()) {
            qCDebug(appLog) << "property ORDER_JSON is valid";
            if(m_pUnCompressPage) {
                qCDebug(appLog) << "m_pUnCompressPage is not null";
                QVariantMap mapdata = m_pUnCompressPage->mapOrderJson();
                if(mapdata.contains(ORDER_EDIT)) {
                    qCDebug(appLog) << "mapdata contains ORDER_EDIT";
                    bShowAddBtn = mapdata.value(ORDER_EDIT).toBool();
                    m_pOpenAction->setEnabled(bShowAddBtn);
                }
            }
        }
        setTitleButtonStyle(bShowAddBtn, true, DStyle::StandardPixmap::SP_IncreaseElement);
        titlebar()->setTitle(QFileInfo(m_pUnCompressPage->archiveFullPath()).fileName());
    }
    break;
    case PI_AddCompressProgress: {
        qCDebug(appLog) << "Switching to Add Compress Progress page";
        m_pMainWidget->setCurrentIndex(4);
        setTitleButtonStyle(false, false);
        m_pProgressPage->resetProgress();
        titlebar()->setTitle(tr("Adding files to %1").arg(m_pProgressPage->archiveName()));
    }
    break;
    case PI_CompressProgress: {
        qCDebug(appLog) << "Switching to Compress Progress page";
        m_pMainWidget->setCurrentIndex(4);
        setTitleButtonStyle(false, false);
        m_pProgressPage->resetProgress();
        titlebar()->setTitle(tr("Compressing"));
    }
    break;
    case PI_UnCompressProgress: {
        qCDebug(appLog) << "Switching to Uncompress Progress page";
        m_pMainWidget->setCurrentIndex(4);
        setTitleButtonStyle(false, false);
        m_pProgressPage->resetProgress();
        titlebar()->setTitle(tr("Extracting"));
    }
    break;
    case PI_DeleteProgress: {
        qCDebug(appLog) << "Switching to Delete Progress page";
        m_pMainWidget->setCurrentIndex(4);
        setTitleButtonStyle(false, false);
        m_pProgressPage->resetProgress();
        titlebar()->setTitle(tr("Deleting"));
    }
    break;
    case PI_RenameProgress: {
        qCDebug(appLog) << "Switching to Rename Progress page";
        m_pMainWidget->setCurrentIndex(4);
        setTitleButtonStyle(false, false);
        m_pProgressPage->resetProgress();
        titlebar()->setTitle(tr("Renaming"));
    }
    break;
    case PI_ConvertProgress: {
        qCDebug(appLog) << "MainWindow::refreshPage PI_ConvertProgress";
        m_pMainWidget->setCurrentIndex(4);
        setTitleButtonStyle(false, false);
        m_pProgressPage->resetProgress();
        titlebar()->setTitle(tr("Converting"));
    }
    break;
    case PI_CommentProgress: {
        qCDebug(appLog) << "MainWindow::refreshPage PI_CommentProgress";
        m_pMainWidget->setCurrentIndex(4);
        setTitleButtonStyle(false, false);
        m_pProgressPage->resetProgress();
        titlebar()->setTitle(tr("Updating comments")); // 正在更新注释
    }
    break;
    case PI_Success: {
        qCDebug(appLog) << "MainWindow::refreshPage PI_Success";
        m_pMainWidget->setCurrentIndex(5);
        setTitleButtonStyle(false, false);
        titlebar()->setTitle("");
    }
    break;
    case PI_Failure: {
        qCDebug(appLog) << "MainWindow::refreshPage PI_Failure";
        m_pMainWidget->setCurrentIndex(6);
        setTitleButtonStyle(false, false);
        titlebar()->setTitle("");
    }
    break;
    case PI_Loading: {
        qCDebug(appLog) << "MainWindow::refreshPage PI_Loading";
        m_pMainWidget->setCurrentIndex(7);
        setTitleButtonStyle(false, false);
        titlebar()->setTitle("");
    }
    break;
    }
    //压缩文件焦点需压缩文件名上
    if(m_ePageID == PI_CompressSetting) {
        qCDebug(appLog) << "m_ePageID is PI_CompressSetting, return";
        return;
    }
    //切换界面后焦点默认在标题栏上
    this->titlebar()->setFocus();
}

qint64 MainWindow::calSelectedTotalFileSize(const QStringList &files)
{
    qCDebug(appLog) << "Calculating total size of selected files, count:" << files.size();
    QElapsedTimer time1;
    time1.start();
    qCDebug(appLog) << "File size calculation started";

    m_stCompressParameter.qSize = 0;

    foreach (QString file, files) {
        QFileInfo fi(file);
        if (fi.isFile()) {  // 如果为文件，直接获取大小
            qCDebug(appLog) << "Calculate file size:" << file;
            qint64 curFileSize = fi.size();

#ifdef __aarch64__
            if (maxFileSize_ < curFileSize) {
                maxFileSize_ = curFileSize;
            }
#endif
            m_stCompressParameter.qSize += curFileSize;
        } else if (fi.isDir()) {    // 如果是文件夹，递归获取所有子文件大小总和
            qCDebug(appLog) << "Calculate directory size:" << file;
#if QT_VERSION < QT_VERSION_CHECK(6 ,0, 0)
            QtConcurrent::run(this, &MainWindow::calFileSizeByThread, file);
#else
            QtConcurrent::run([this, file](){
                calFileSizeByThread(file);
            });
#endif
        }
    }

    // 等待线程池结束
    QThreadPool::globalInstance()->waitForDone();
    qCInfo(appLog) << QString("计算大小线程结束，耗时:%1ms，文件总大小:%2B").arg(time1.elapsed()).arg(m_stCompressParameter.qSize);

    return m_stCompressParameter.qSize;
}

void MainWindow::calFileSizeByThread(const QString &path)
{
    qCDebug(appLog) << "Calculating folder size:" << path;
    QDir dir(path);
    if (!dir.exists()) {
        qCWarning(appLog) << "Directory does not exist:" << path;
        return;
    }

    // 获得文件夹中的文件列表
    QFileInfoList list = dir.entryInfoList(QDir::AllEntries | QDir::System
                                           | QDir::NoDotAndDotDot | QDir::Hidden);
    qCDebug(appLog) << "Found" << list.count() << "items in directory:" << path;

    for (int i = 0; i < list.count(); ++i) {
        QFileInfo fileInfo = list.at(i);
        if (fileInfo.isDir()) {
            qCDebug(appLog) << "Processing subdirectory:" << fileInfo.filePath();
            // 如果是文件夹 则将此文件夹放入线程池中进行计算
#if QT_VERSION < QT_VERSION_CHECK(6 ,0, 0)
            QtConcurrent::run(this, &MainWindow::calFileSizeByThread, fileInfo.filePath());
#else
            QtConcurrent::run([this, fileInfo](){
                calFileSizeByThread(fileInfo.filePath());
            });
#endif
        } else {
            mutex.lock();
            // 如果是文件则直接计算大小
            qint64 curFileSize = fileInfo.size();
#ifdef __aarch64__
            if (maxFileSize_ < curFileSize) {
                qCDebug(appLog) << "Updating max file size to:" << curFileSize;
                maxFileSize_ = curFileSize;
            }
#endif
            m_stCompressParameter.qSize += curFileSize;
            mutex.unlock();
            qCDebug(appLog) << "Processed file:" << fileInfo.filePath() << "size:" << curFileSize;
        }
    }
    qCDebug(appLog) << "Finished calculating size for directory:" << path;
}

void MainWindow::setTitleButtonStyle(bool bVisible, bool bVisible2, DStyle::StandardPixmap pixmap)
{
    qCDebug(appLog) << "MainWindow::setTitleButtonStyle" << bVisible << bVisible2 << pixmap;
    m_pTitleWidget->setVisible(bVisible || bVisible2);
    m_pTitleWidget->setTitleButtonStyle(bVisible, bVisible2, pixmap);
}

void MainWindow::loadArchive(const QString &strArchiveFullPath)
{
    qCDebug(appLog) << "Loading archive:" << strArchiveFullPath;
    if (!QFileInfo(strArchiveFullPath).isReadable()) {
        qCWarning(appLog) << "No permission to load archive:" << strArchiveFullPath;
        TipDialog dialog(this);
        dialog.showDialog(tr("You do not have permission to load %1").arg(strArchiveFullPath), tr("OK", "button"), DDialog::ButtonNormal);
        return;
    }

    PERF_PRINT_BEGIN("POINT-05", "加载时间");
    m_operationtype = Operation_Load;
    qCDebug(appLog) << "Archive load operation started";

    //处理分卷包名称
    QString transFile = strArchiveFullPath;
    qCDebug(appLog) << "Processing split archive name";
    QStringList listSupportedMimeTypes = PluginManager::get_instance().supportedWriteMimeTypes(PluginManager::SortByComment);     // 获取支持的压缩格式
    CustomMimeType mimeType = determineMimeType(transFile);
    qCDebug(appLog) << "Archive mime type:" << mimeType.name();

    // 构建压缩包加载之后的数据
    m_stUnCompressParameter.strFullPath = strArchiveFullPath;
    UiTools::transSplitFileName(transFile, m_stUnCompressParameter.eSplitVolume);
    QFileInfo fileinfo(transFile);
    if (!fileinfo.exists()) {
        // 分卷不完整（损坏）
        qCCritical(appLog) << "Split archive volume missing:" << transFile;
        m_ePageID = PI_Failure;
        showErrorMessage(FI_Load, EI_ArchiveMissingVolume);
        return;
    }

    m_stUnCompressParameter.bCommentModifiable = (mimeType.name() == "application/zip") ? true : false;
    m_stUnCompressParameter.bMultiplePassword = (mimeType.name() == "application/zip") ? true : false;
    m_stUnCompressParameter.bModifiable = (listSupportedMimeTypes.contains(mimeType.name()) && fileinfo.isWritable()
                                           && m_stUnCompressParameter.eSplitVolume == UnCompressParameter::ST_No); // 支持压缩且文件可写的非分卷格式才能修改数据
    qCDebug(appLog) << "Archive properties - modifiable:" << m_stUnCompressParameter.bModifiable 
            << ", commentModifiable:" << m_stUnCompressParameter.bCommentModifiable
            << ", multiplePassword:" << m_stUnCompressParameter.bMultiplePassword;

    // 监听压缩包
    qCDebug(appLog) << "Setting up archive file watcher";
    watcherArchiveFile(transFile);
    if(property(ORDER_JSON).isValid()) {
        if(m_pUnCompressPage)
            m_pUnCompressPage->setProperty(ORDER_JSON, property(ORDER_JSON));
    }
    m_pUnCompressPage->setArchiveFullPath(transFile, m_stUnCompressParameter);     // 设置压缩包全路径和是否分卷
    qCDebug(appLog) << "Archive path set to:" << transFile;

    // 根据是否可修改压缩包标志位设置打开文件选项是否可用
    m_pTitleWidget->setTitleButtonEnable(m_stUnCompressParameter.bModifiable);
    m_pOpenAction->setEnabled(m_stUnCompressParameter.bModifiable);
    qCDebug(appLog) << "UI controls enabled state set based on archive properties";

    // 设置默认解压路径
    if (m_pSettingDlg->getDefaultExtractPath().isEmpty()) {
        qCDebug(appLog) << "Setting default extract path to archive location:" << fileinfo.absolutePath();
        m_pUnCompressPage->setDefaultUncompressPath(fileinfo.absolutePath());  // 设置默认解压路径
    } else {
        qCDebug(appLog) << "Setting default extract path from settings:" << m_pSettingDlg->getDefaultExtractPath();
        m_pUnCompressPage->setDefaultUncompressPath(m_pSettingDlg->getDefaultExtractPath());  // 设置默认解压路径
    }

    // zip分卷指定使用cli7zplugin
    UiTools::AssignPluginType eType = (UnCompressParameter::ST_Zip == m_stUnCompressParameter.eSplitVolume) ?
                                      (UiTools::AssignPluginType::APT_Cli7z) : (UiTools::AssignPluginType::APT_Auto);
    qCDebug(appLog) << "Using plugin type:" << static_cast<int>(eType);
    
    // 加载操作
    if (ArchiveManager::get_instance()->loadArchive(transFile, eType)) {
        qCDebug(appLog) << "Archive load started, showing loading page";
        m_pLoadingPage->setDes(tr("Loading, please wait..."));
        m_pLoadingPage->startLoading();     // 开始加载
        m_ePageID = PI_Loading;
    } else {
        qCCritical(appLog) << "No available plugin for archive type:" << mimeType.name();
        // 无可用插件，回到首页
        m_ePageID = PI_Home;
        refreshPage();
        show();
        // 提示无插件
        TipDialog dialog(this);
        dialog.showDialog(tr("Plugin error"), tr("OK", "button"), DDialog::ButtonNormal);
    }
    qCDebug(appLog) << "Archive load operation completed";
}

void MainWindow::timerEvent(QTimerEvent *event)
{
    // qCDebug(appLog) << "MainWindow::timerEvent" << event->timerId();
    if (m_iInitUITimer == event->timerId()) {
        if (!m_initFlag) {
            // 初始化界面
            qCInfo(appLog) << "Initializing UI components";
            initUI();
            initConnections();
            m_initFlag = true;
        }

        killTimer(m_iInitUITimer);
        m_iInitUITimer = 0;
        qCDebug(appLog) << "UI initialization timer stopped";
    } else if (m_iCompressedWatchTimerID == event->timerId()) {
        qCDebug(appLog) << "Checking compressed files status";
        // 对压缩文件的监控
        QStringList listFiles = m_pCompressPage->compressFiles();
        qCDebug(appLog) << "Monitoring" << listFiles.count() << "compressed files";

        for (int i = 0; i < listFiles.count(); i++) {
            QFileInfo info(listFiles[i]);

            if (!info.exists()) {
                qCWarning(appLog) << "Compressed file missing:" << listFiles[i];
                // 先暂停操作
                ArchiveManager::get_instance()->pauseOperation();
                qCDebug(appLog) << "Paused current operation due to file change";

                QString displayName = UiTools::toShortString(info.fileName());
                QString strTips = tr("%1 was changed on the disk, please import it again.").arg(displayName);

                TipDialog dialog(this);
                dialog.showDialog(strTips, tr("OK", "button"), DDialog::ButtonNormal);

                m_pCompressPage->refreshCompressedFiles(true, listFiles[i]);
                qCDebug(appLog) << "Refreshed compressed files list";

                ArchiveManager::get_instance()->cancelOperation();
                qCDebug(appLog) << "Canceled current operation";

                // 返回到列表界面
                if (m_ePageID != PI_Compress) {
                    qCDebug(appLog) << "Switching to compress page";
                    m_ePageID = PI_Compress;
                    refreshPage();
                }

                // 如果待压缩文件列表数目为空，回到首页
                if (m_pCompressPage->compressFiles().count() == 0) {
                    qCDebug(appLog) << "No more files to compress, switching to home page";
                    m_ePageID = PI_Home;
                    refreshPage();
                }
            }
        }
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // qCDebug(appLog) << "MainWindow::closeEvent";
    if (m_operationtype != Operation_NULL) {
        qCDebug(appLog) << "Application close requested with ongoing operation";
        // 保存当前操作的状态以便还原操作
        bool isPause = m_pProgressPage->isPause();
        qCInfo(appLog) << "Current operation status before close - paused:" << isPause;
        // 当前还有操作正在进行
        slotPause();    // 先暂停当前操作
        qCDebug(appLog) << "Operation paused for close confirmation";

        // 创建询问关闭对话框
        SimpleQueryDialog dialog(this);
        int iResult = dialog.showDialog(tr("Are you sure you want to stop the ongoing task?"), tr("Cancel", "button"), DDialog::ButtonNormal, tr("Confirm", "button"), DDialog::ButtonRecommend);
        
        // 点击确认时，停止当前操作，关闭应用
        if (QDialog::Accepted == iResult) {
            qCDebug(appLog) << "User confirmed close, canceling operation";
            slotCancel();       // 执行取消操作
            event->accept();
        } else {
            qCDebug(appLog) << "User canceled close request";
            if (!isPause) {  // 之前未暂停
                qCDebug(appLog) << "Resuming operation";
                slotContinue(); // 继续之前的操作
            }
            event->ignore();    // 忽略退出
        }
    } else {
        qCDebug(appLog) << "Application closed with no ongoing operations";
        event->accept();    // 忽略退出
    }
}

bool MainWindow::checkSettings(const QString &file)
{
    qCDebug(appLog) << "Checking file settings for:" << file;
    QFileInfo info(file);
    if (!info.exists()) {
        qCWarning(appLog) << "File does not exist:" << file;
        // 文件不存在
        TipDialog dialog(this);
        moveDialogToCenter(&dialog);
        dialog.showDialog(tr("No such file or directory"), tr("OK", "button"), DDialog::ButtonNormal);
        return false;
    } else {
        if (!info.isReadable()) {
            qCWarning(appLog) << "No read permission for file:" << file;
            TipDialog dialog(this);
            dialog.showDialog(tr("You do not have permission to load %1").arg(file), tr("OK", "button"), DDialog::ButtonNormal);
            return false;
        }

        if (info.isDir()) {
            qCDebug(appLog) << "Selected item is a directory:" << file;
            // 选择打开的是文件夹
            TipDialog dialog(this);
            moveDialogToCenter(&dialog);
            dialog.showDialog(tr("The file format is not supported by Archive Manager"), tr("OK", "button"), DDialog::ButtonNormal);
            return false;
        } else {
            qCDebug(appLog) << "Checking file mime type";
            // 文件判断
            QString fileMime;
            bool existMime = false; // 在设置界面是否被勾选
            bool bArchive = false; // 是否是应用支持解压的格式
            bool mimeIsChecked = true; // 默认该格式被勾选

            // 判断内容
            if (file.isEmpty()) {
                qCDebug(appLog) << "Empty file path";
                existMime = true;
            } else {
                fileMime = determineMimeType(file).name();
                qCDebug(appLog) << "Detected mime type:" << fileMime;
                if (fileMime.contains("application/"))
                    fileMime = fileMime.remove("application/");

                if (fileMime.size() > 0) {
                    existMime = UiTools::isExistMimeType(fileMime, bArchive);
                    qCDebug(appLog) << "Mime type exists in settings:" << existMime << ", is archive:" << bArchive;
                } else {
                    qCDebug(appLog) << "Unknown mime type";
                    existMime = false;
                }
            }

            // 若在关联类型中没有找到勾选的此格式
            if (!existMime) {
                QString str;
                if (bArchive) {
                    qCDebug(appLog) << "Archive format not enabled in settings";
                    // 如果是压缩包，提示勾选关联类型
                    str = tr("Please check the file association type in the settings of Archive Manager");
                } else {
                    qCDebug(appLog) << "Unsupported file format";
                    // 如果不是压缩包，提示非支持的压缩格式
                    str = tr("The file format is not supported by Archive Manager");
                }

                // 弹出提示对话框
                TipDialog dialog;
                moveDialogToCenter(&dialog);

                int re = dialog.showDialog(str, tr("OK", "button"), DDialog::ButtonNormal);
                if (re != 1) { // ？
                    mimeIsChecked = false;
                    qCDebug(appLog) << "User chose not to proceed with unsupported format";
                }
            }

            qCDebug(appLog) << "File check completed, result:" << mimeIsChecked;
            return mimeIsChecked;
        }
    }
}

bool MainWindow::handleApplicationTabEventNotify(QObject *obj, QKeyEvent *evt)
{
    qCDebug(appLog) << "Handling tab event for object:" << obj->objectName() << "key:" << evt->key();
#if 0
    if (!m_pUnCompressPage || !m_pCompressPage /*|| !m_pCompressSetting*/) {
        qCDebug(appLog) << "Required pages not initialized";
        return false;
    }

    QObject *pLastObj = nullptr;
    if (UiTools::isWayland()) {
        pLastObj = titlebar()->findChild<DWindowOptionButton *>("DTitlebarDWindowOptionButton");
    } else {
        pLastObj = titlebar()->findChild<DWindowCloseButton *>("DTitlebarDWindowCloseButton");
    }

    int keyOfEvent = evt->key();
    if (Qt::Key_Tab == keyOfEvent) { //tab焦点顺序：从上到下，从左到右
        if (obj == titlebar()) { //焦点顺序：标题栏设置按钮->标题栏按钮
            if (m_pTitleButton->isVisible() && m_pTitleButton->isEnabled()) {
                m_pTitleButton->setFocus(Qt::TabFocusReason);
                return true;
            } if (m_pTitleCommentButton->isVisible() && m_pTitleCommentButton->isEnabled()) {
                m_pTitleCommentButton->setFocus(Qt::TabFocusReason);
                return true;
            } else {
                return false;
            }
        } else if (obj->objectName() == "CommentButton") { //焦点顺序：标题栏按钮->标题栏设置按钮
            titlebar()->setFocus(Qt::TabFocusReason);
            //titlebar不截获屏蔽掉,因为让他继续往下一menubutton发送tab
            //  return  true;
        } else if (obj->objectName() == "TitleButton" && !(m_pTitleCommentButton->isVisible() && m_pTitleCommentButton->isEnabled())) { //焦点顺序：标题栏按钮->标题栏设置按钮
            titlebar()->setFocus(Qt::TabFocusReason);
            //titlebar不截获屏蔽掉,因为让他继续往下一menubutton发送tab
            //  return  true;
        } else if (obj->objectName() == "gotoPreviousLabel") { //焦点顺序：返回上一页->文件列表
            switch (m_ePageID) {
            case PI_UnCompress:
                m_pUnCompressPage->getUnCompressView()->setFocus(Qt::TabFocusReason);
                break;
            case PI_Compress:
                m_pCompressPage->getCompressView()->setFocus(Qt::TabFocusReason);
                break;
            default:
                return false;
            }
            return true;
        } else if (obj->objectName() == "TableViewFile") { //焦点顺序：文件列表->解压路径按钮/下一步按钮
            switch (m_ePageID) {
            case PI_UnCompress:
                m_pUnCompressPage->getUncompressPathBtn()->setFocus(Qt::TabFocusReason);
                break;
            case PI_Compress:
                m_pCompressPage->getNextBtn()->setFocus(Qt::TabFocusReason);
                break;
            default:
                return false;
            }
            return true;
        } else if (obj == pLastObj) { //焦点顺序：关闭应用按钮->返回上一页/文件列表/压缩类型选择
            switch (m_ePageID) {
            case PI_UnCompress:
                if (m_pUnCompressPage->getUnCompressView()->getHeaderView()->getpreLbl()->isVisible()) {
                    m_pUnCompressPage->getUnCompressView()->getHeaderView()->getpreLbl()->setFocus(Qt::TabFocusReason);
                } else {
                    m_pUnCompressPage->getUnCompressView()->setFocus(Qt::TabFocusReason);
                }
                break;
            case PI_Compress:
                if (m_pCompressPage->getCompressView()->getHeaderView()->getpreLbl()->isVisible()) {
                    m_pCompressPage->getCompressView()->getHeaderView()->getpreLbl()->setFocus(Qt::TabFocusReason);
                } else {
                    m_pCompressPage->getCompressView()->setFocus(Qt::TabFocusReason);
                }
                break;
            case PI_CompressSetting:
                m_pCompressSettingPage->getClickLbl()->setFocus(Qt::TabFocusReason);
                break;
            default:
                return false;
            }
            return true;
        }
    } else if (Qt::Key_Backtab == keyOfEvent) { //shift+tab 焦点顺序，与tab焦点顺序相反
        if (obj == pLastObj) {
            if (m_pTitleCommentButton->isVisible() && m_pTitleCommentButton->isEnabled()) {
                m_pTitleCommentButton->setFocus(Qt::BacktabFocusReason);
                return true;
            } else if (m_pTitleButton->isVisible() && m_pTitleButton->isEnabled()) {
                m_pTitleButton->setFocus(Qt::BacktabFocusReason);
                return true;
            } else {
                return false;
            }
        } else if (obj->objectName() == "TitleButton") {
            switch (m_ePageID) {
            case PI_UnCompress:
                m_pUnCompressPage->getUnCompressBtn()->setFocus(Qt::BacktabFocusReason);
                break;
            case PI_Compress:
                m_pCompressPage->getNextBtn()->setFocus(Qt::TabFocusReason);
                break;
            case PI_CompressSetting:
                m_pCompressSettingPage->getCompressBtn()->setFocus(Qt::BacktabFocusReason);
                break;
            default:
                return false;
            }
            return true;
        } else if (obj->objectName() == "TableViewFile") {
            if (nullptr != qobject_cast<DataTreeView *>(obj) && qobject_cast<DataTreeView *>(obj)->getHeaderView()->getpreLbl()->isVisible()) {
                qobject_cast<DataTreeView *>(obj)->getHeaderView()->getpreLbl()->setFocus(Qt::BacktabFocusReason);
            } else {
                DWindowCloseButton *closeButton = titlebar()->findChild<DWindowCloseButton *>("DTitlebarDWindowCloseButton");
                if (nullptr != closeButton) {
                    closeButton->setFocus(Qt::BacktabFocusReason);
                }
            }
            return true;
        } else if (obj->objectName() == "ClickTypeLabel" || obj->objectName() == "gotoPreviousLabel") {
            DWindowCloseButton *closeButton = titlebar()->findChild<DWindowCloseButton *>("DTitlebarDWindowCloseButton");
            if (closeButton) {
                closeButton->setFocus(Qt::BacktabFocusReason);
            }
            return  true;
        } else if (obj == m_pCompressPage->getNextBtn()) {
            m_pCompressPage->getCompressView()->setFocus(Qt::BacktabFocusReason);
            return true;
        } /*else if (obj == m_pUnCompressPage->getNextbutton()) {
            m_pUnCompressPage->getPathCommandLinkButton()->setFocus(Qt::BacktabFocusReason);
            return true;
        }*/ else if (obj == m_pUnCompressPage->getUncompressPathBtn()) {
            m_pUnCompressPage->getUnCompressView()->setFocus(Qt::BacktabFocusReason);
            return true;
        }
    } else if (Qt::Key_Left == keyOfEvent || Qt::Key_Up == keyOfEvent) { //Key_Left、Key_Up几处顺序特殊处理*/
        if (obj == m_pCompressPage->getNextBtn()) {
            m_pCompressPage->getCompressView()->setFocus(Qt::BacktabFocusReason);
            return true;
        } else if (obj == m_pUnCompressPage->getUnCompressBtn()) {
            m_pUnCompressPage->getUncompressPathBtn()->setFocus(Qt::BacktabFocusReason);
            return true;
        } else if (obj == m_pUnCompressPage->getUncompressPathBtn()) {
            m_pUnCompressPage->getUnCompressView()->setFocus(Qt::BacktabFocusReason);
            return true;
        }
    }
#endif
    return false;
}

void MainWindow::handleQuit()
{
    qCDebug(appLog) << "Handling application quit request";
    // 关闭处理
    close();
}

void MainWindow::slotHandleArguments(const QStringList &listParam, MainWindow::ArgumentType eType)
{
    qCInfo(appLog) << listParam;
    if (!m_initFlag) {
        // 初始化界面
        qCInfo(appLog) << "初始化界面";
        initUI();
        initConnections();
        m_initFlag = true;
    }

    if (listParam.count() == 0) {
        delayQuitApp();
        return;
    }

    qCInfo(appLog) << "处理传入参数";

    switch (eType) {
    case AT_Open: {         // 打开操作
        if (!handleArguments_Open(listParam)) {
            delayQuitApp();
            return;
        }
    }
    break;
    case AT_RightMenu: {    // 右键操作
        if (!handleArguments_RightMenu(listParam)) {
            delayQuitApp();
            return;
        }
    }
    break;
    case AT_DragDropAdd: {       // 拖拽追加操作
        if (!handleArguments_Append(listParam)) {
            delayQuitApp();
            return;
        }
    }
    break;
    }

// 刷新界面并显示
    refreshPage();
    show();
}

void MainWindow::slotTitleBtnClicked()
{
    qCDebug(appLog) << "Title button clicked, current page:" << m_ePageID;
    if (PI_Home == m_ePageID || PI_Compress == m_ePageID || PI_UnCompress == m_ePageID) {
        qCDebug(appLog) << "Opening file selection dialog";
        // 通过文件选择对话框选择文件进行操作
        slotChoosefiles();
    } else if (PI_CompressSetting == m_ePageID) {
        qCDebug(appLog) << "Returning from compress settings page";
        // 压缩设置界面点击 返回
        m_ePageID = PI_Compress;
        refreshPage();
    }
}

void MainWindow::slotChoosefiles()
{
    qCDebug(appLog) << "Preparing file selection dialog";
    if(property(ORDER_JSON).isValid()) {
        qCDebug(appLog) << "Checking order JSON restrictions";
        if(m_pUnCompressPage) {
            QVariantMap mapdata = m_pUnCompressPage->mapOrderJson();
            if(mapdata.contains(ORDER_EDIT)) {
                if(!mapdata.value(ORDER_EDIT).toBool()) {
                    qCDebug(appLog) << "Operation restricted by order JSON";
                    return;
                }
            }
        }
    }
    // 创建文件选择对话框
    qCDebug(appLog) << "Creating file dialog";
    DFileDialog dialog(this);
    dialog.setAcceptMode(DFileDialog::AcceptOpen);
    dialog.setFileMode(DFileDialog::ExistingFiles);
    dialog.setAllowMixedSelection(true);

    // 获取配置中历史选择路径
    QString historyDir = m_pSettings->value("dir").toString();

    // 若历史选择路径为空，则默认为主目录
    if (historyDir.isEmpty()) {
        historyDir = QDir::homePath();
    }

    dialog.setDirectory(historyDir);    // 设置对话框打开时的路径

    const int mode = dialog.exec();

    // 保存选中路径至配置中
    m_pSettings->setValue("dir", dialog.directoryUrl().toLocalFile());

    // 关闭或取消不处理
    if (mode != QDialog::Accepted) {
        qCDebug(appLog) << "File dialog canceled";
        return;
    }

    QStringList listSelFiles = dialog.selectedFiles();
    if (listSelFiles.count() == 0)
        return;

    // 判断是否是本地设备文件，过滤 手机 网络 ftp smb 等
    for (const auto &url : listSelFiles) {
        if (!UiTools::isLocalDeviceFile(url)) {
            qCWarning(appLog) << "Non-local file selected, aborting:" << url;
            // 提示用户无法添加非本地设备文件
            TipDialog dialog(this);
            moveDialogToCenter(&dialog);
            dialog.showDialog(tr("Unable to add system files or network files, please select files on local devices"), tr("OK", "button"), DDialog::ButtonNormal);
            return;
        }

    }

    if (PI_Home == m_ePageID) {
        if (listSelFiles.count() == 1 && UiTools::isArchiveFile(listSelFiles[0])) {
            // 压缩包加载
            loadArchive(listSelFiles[0]);
        } else {
            // 添加压缩文件
            m_pCompressPage->addCompressFiles(listSelFiles);
            m_ePageID = PI_Compress;
        }
        refreshPage();
    } else if (PI_Compress == m_ePageID) {
        // 添加压缩文件
        m_pCompressPage->addCompressFiles(listSelFiles);
    } else if (PI_UnCompress == m_ePageID) {
        // 追加压缩
        m_pUnCompressPage->addNewFiles(listSelFiles);
    } else if (PI_CompressSetting == m_ePageID) {
        // 追加压缩
        m_pCompressPage->addCompressFiles(listSelFiles);
        m_ePageID = PI_Compress;
        refreshPage();
    }
}

void MainWindow::slotDragSelectedFiles(const QStringList &listFiles)
{
    qCDebug(appLog) << "Processing drag selected files, count:" << listFiles.count();
    // 未选择任何文件
    if (listFiles.count() == 0) {
        qCDebug(appLog) << "No files selected";
        return;
    }

    /* 当选择的文件数目大于1时，执行压缩流程
    *  若数目为1，根据文件格式判断是压缩还是需要解压
    */
    if (listFiles.count() > 1) {
        m_ePageID = PI_Compress;
        m_pCompressPage->addCompressFiles(listFiles);       // 添加压缩文件
    } else {
        if (UiTools::isArchiveFile(listFiles[0])) {     // 压缩文件处理

            loadArchive(listFiles[0]);
        } else {        // 普通文件处理
            m_ePageID = PI_Compress;
            m_pCompressPage->addCompressFiles(listFiles);       // 添加压缩文件
        }
    }

    refreshPage();      // 刷新界面
}

void MainWindow::slotCompressLevelChanged(bool bRootIndex)
{
    qCDebug(appLog) << "MainWindow::slotCompressLevelChanged" << bRootIndex;
    m_pOpenAction->setEnabled(bRootIndex);
    m_pTitleWidget->setTitleButtonVisible(bRootIndex);
}

void MainWindow::slotCompressNext()
{
    qCDebug(appLog) << "Preparing for compression";
    QStringList listCompressFiles = m_pCompressPage->compressFiles();       // 获取待压缩的文件
    qCDebug(appLog) << "Compressing" << listCompressFiles.count() << "files";
    
    qint64 totalSize = calSelectedTotalFileSize(listCompressFiles);
    qCDebug(appLog) << "Total size of files to compress:" << totalSize << "bytes";
    
    m_pCompressSettingPage->setFileSize(listCompressFiles, totalSize);

    // 刷新界面 切换到压缩设置界面
    m_ePageID = PI_CompressSetting;
    refreshPage();
    qCDebug(appLog) << "Switched to compress settings page";
}

void MainWindow::slotCompress(const QVariant &val)
{
    qCInfo(appLog) << "Compression started";
    m_operationtype = Operation_Create;

    m_stCompressParameter = val.value<CompressParameter>();    // 获取压缩参数
    qCDebug(appLog) << "Compression parameters:" 
             << "Type:" << m_stCompressParameter.strMimeType
             << "Encryption:" << m_stCompressParameter.bEncryption
             << "Split:" << m_stCompressParameter.bSplit
             << "Threads:" << m_stCompressParameter.iCPUTheadNum;

    QStringList listFiles = m_pCompressPage->compressFiles();   // 获取待压缩文件
    qCDebug(appLog) << "Files to compress:" << listFiles;

    if (listFiles.count() == 0) {
        qCWarning(appLog) << "No files to compress";
        return;
    }

    if (m_stCompressParameter.bBatchCreate) {
        // 批量模式按绝对路径去重，避免不同目录下的同名文件被误删
        QHash<QString, FileEntry> mapEntries;
        for (const FileEntry &entry : m_pCompressPage->getEntrys()) {
            if (!entry.strFullPath.isEmpty()) {
                mapEntries.insert(QFileInfo(entry.strFullPath).absoluteFilePath(), entry);
            }
        }

        QStringList listBatchFiles;
        QList<FileEntry> listBatchEntry;
        QSet<QString> setSeenFiles;
        for (const QString &strFile : listFiles) {
            const QString strKey = QFileInfo(strFile).absoluteFilePath();
            if (setSeenFiles.contains(strKey)) {
                continue;
            }
            setSeenFiles.insert(strKey);

            FileEntry entry = mapEntries.value(strKey);
            if (entry.strFullPath.isEmpty()) {
                entry.strFullPath = strFile;
                entry.strFileName = QFileInfo(strFile).fileName();
                entry.isDirectory = QFileInfo(strFile).isDir();
            } else {
                entry.strFullPath = strFile;
            }
            listBatchFiles << strFile;
            listBatchEntry << entry;
        }
        listFiles = listBatchFiles;
        if (listFiles.isEmpty()) {
            m_operationtype = Operation_NULL;
            return;
        }

        // 从压缩包名提取后缀，正确处理多段后缀（如 tar.gz、tar.bz2）
        const QString strSuffix = archiveSuffixFromName(m_stCompressParameter.strArchiveName);
        if (!checkHerePath(m_stCompressParameter.strTargetPath)) {
            m_operationtype = Operation_NULL;
            return;
        }
        QStringList listTargetPaths = generateBatchTargetPaths(listFiles, strSuffix, m_stCompressParameter.strTargetPath);
        BatchConflictResult conflictResult;
        if (!resolveBatchTargetConflicts(listFiles, listTargetPaths, &listBatchEntry,
                                         m_stCompressParameter.bSplit, &conflictResult)) {
            m_operationtype = Operation_NULL;
            return;
        }
        if (listFiles.isEmpty()) {
            if (!conflictResult.listSkippedItems.isEmpty()) {
                showBatchFailurePage(0, conflictResult.listSkippedItems,
                                     conflictResult.listSkippedReasons,
                                     StartupType::ST_Compresstozip7z == m_eStartupType);
            }
            m_operationtype = Operation_NULL;
            return;
        }

        CompressOptions options;
        options.bEncryption = m_stCompressParameter.bEncryption;
        options.strPassword = m_stCompressParameter.strPassword;
        options.strEncryptionMethod = m_stCompressParameter.strEncryptionMethod;
        options.strCompressionMethod = m_stCompressParameter.strCompressionMethod;
        options.bHeaderEncryption = m_stCompressParameter.bHeaderEncryption;
        options.bSplit = m_stCompressParameter.bSplit;
        options.iVolumeSize = m_stCompressParameter.iVolumeSize;
        options.iCompressionLevel = m_stCompressParameter.iCompressionLevel;
        options.bTar_7z = m_stCompressParameter.bTar_7z;
        options.iCPUTheadNum = m_stCompressParameter.iCPUTheadNum;

        m_iBatchSuccessCount = 0;
        m_iBatchFailedCount = 0;
        m_listBatchFailedItems.clear();
        m_listBatchFailedReasons.clear();
        m_listBatchSuccessPaths.clear();

        m_stBatchCreateParam.listFiles = listFiles;
        m_stBatchCreateParam.listTargetPaths = listTargetPaths;
        m_stBatchCreateParam.listEntries = listBatchEntry;
        m_stBatchCreateParam.listSkippedItems = conflictResult.listSkippedItems;
        m_stBatchCreateParam.listSkippedReasons = conflictResult.listSkippedReasons;
        m_stBatchCreateParam.listOverwriteTargets = conflictResult.listOverwriteTargets;
        m_stBatchCreateParam.options = options;
        m_stBatchCreateParam.strSuffix = strSuffix;
        m_stBatchCreateParam.strMimeType = m_stCompressParameter.strMimeType;

        m_pProgressPage->setProgressType(PT_Compress);
        m_pProgressPage->setTotalSize(0);
        m_pProgressPage->setArchiveName(tr("Batch compress"));
        m_pProgressPage->restartTimer();
        m_pProgressPage->setPushButtonCheckable(false, false);
        m_ePageID = PI_CompressProgress;
        refreshPage();

        if (nullptr != m_mywork) {
            m_mywork->deleteLater();
            m_mywork = nullptr;
        }
        m_mywork = new CalculateSizeThread(listFiles, QString(), listBatchEntry, options, this);
        m_mywork->setBatchMode(true);
        connect(m_mywork, &CalculateSizeThread::signalFinishCalculateSize,
                this, &MainWindow::slotBatchFinishCalculateSize);
        m_mywork->start();
        return;
    }

    // 创建压缩所需相关数据，调用压缩参数
    QList<FileEntry> listEntry;
    QString strDestination;
    CompressOptions options;

    // 构建压缩文件数据
    listEntry = m_pCompressPage->getEntrys();
    if (!prepareCompressAliasEntries(listEntry)) {
        return;
    }
    strDestination = m_stCompressParameter.strTargetPath + QDir::separator() + m_stCompressParameter.strArchiveName;

    // 构建压缩参数
    options.bEncryption = m_stCompressParameter.bEncryption;
    options.strPassword = m_stCompressParameter.strPassword;
    options.strEncryptionMethod = m_stCompressParameter.strEncryptionMethod;
    options.strCompressionMethod = m_stCompressParameter.strCompressionMethod;
    options.bHeaderEncryption = m_stCompressParameter.bHeaderEncryption;
    options.bSplit = m_stCompressParameter.bSplit;
    options.iVolumeSize = m_stCompressParameter.iVolumeSize;
    options.iCompressionLevel = m_stCompressParameter.iCompressionLevel;
    options.qTotalSize = m_stCompressParameter.qSize;
    options.bTar_7z = m_stCompressParameter.bTar_7z;
    options.iCPUTheadNum = m_stCompressParameter.iCPUTheadNum;

    UiTools::AssignPluginType eType = determinePluginType(options,
#ifdef __aarch64__
        maxFileSize_,
#else
        0,
#endif
        m_stCompressParameter.strMimeType,
        m_stCompressParameter.strArchiveName,
        m_stCompressParameter.strPassword,
        m_stCompressParameter.qSize,
        m_stCompressParameter.iCPUTheadNum);

    // 必须先切换进度界面再启动压缩：cli7z 等同步插件在 MTP 目标下的完成链会在
    // createArchive() 调用内部同步执行并切至成功/失败页，若之后才切进度页，
    // 会把结果页覆盖回进度页，导致界面永久停留在"正在压缩"
    m_pProgressPage->setProgressType(PT_Compress);
    m_pProgressPage->setTotalSize(m_stCompressParameter.qSize);
    m_pProgressPage->setArchiveName(m_stCompressParameter.strArchiveName);
    m_pProgressPage->restartTimer();

    m_operationtype = Operation_Create;
    m_ePageID = PI_CompressProgress;
    refreshPage();

    if (!ArchiveManager::get_instance()->createArchive(listEntry, strDestination, options, eType)) {
        cleanupCompressAliasEntries();
        // 无可用插件
        showErrorMessage(FI_Compress, EI_NoPlugin);
    }
}

void MainWindow::slotJobFinished(ArchiveJob::JobType eJobType, PluginFinishType eFinishType, ErrorType eErrorType)
{
    qCInfo(appLog) << "操作类型：" << eJobType << "****结束类型：" << eFinishType << "****错误类型" << eErrorType;

    switch (eFinishType) {
    case PFT_Nomral:
        handleJobNormalFinished(eJobType, eErrorType); // 处理job正常结束
        break;
    // 用户取消操作
    case PFT_Cancel:
        handleJobCancelFinished(eJobType);  // 处理job取消结束
        break;
    // 错误处理
    case PFT_Error:
        handleJobErrorFinished(eJobType, eErrorType);   // 处理job错误结束
        break;
    }

    m_operationtype = Operation_NULL;   // 重置操作类型
    m_fileWriteErrorName.clear();    // 清空记录的创建失败文件

    refreshPage();

    // 拖拽追加或右键压缩成7z、zip，完毕自动关闭界面
    // JT_BatchCreate 部分失败(PFT_Error)时不自动关闭，展示汇总
    if (((PFT_Nomral == eFinishType || PFT_Cancel == eFinishType) && ArchiveJob::JT_Add == eJobType && StartupType::ST_DragDropAdd == m_eStartupType)
            || (StartupType::ST_Compresstozip7z == m_eStartupType
                && !(ArchiveJob::JT_BatchCreate == eJobType && PFT_Error == eFinishType))) {
        delayQuitApp();
    } else if (ArchiveJob::JT_Create == eJobType // 如果是右键压缩，压缩完毕自动关闭界面
               && StartupType::ST_Compress == m_eStartupType && eFinishType == PFT_Nomral) {
        Dtk::Core::DSysInfo::UosEdition edition =  Dtk::Core::DSysInfo::uosEditionType();
        //等于服务器行业版或欧拉版(centos)
        bool isCentos = Dtk::Core::DSysInfo::UosEuler == edition || Dtk::Core::DSysInfo::UosEnterpriseC == edition;

        if (isCentos) {
            delayQuitApp();
        }
    }

    PERF_PRINT_END("POINT-03");
    PERF_PRINT_END("POINT-04");
    PERF_PRINT_END("POINT-05");
}

void MainWindow::slotUncompressClicked(const QString &strUncompressPath)
{
    qCDebug(appLog) << "Starting extraction to path:" << strUncompressPath;
    m_operationtype = Operation_Extract; //解压操作

    QString strArchiveFullPath = m_pUnCompressPage->archiveFullPath();
    ExtractionOptions options;
    ArchiveData stArchiveData = DataManager::get_instance().archiveData();

    // 构建解压参数
    options.strTargetPath = strUncompressPath;
    options.bAllExtract = true;
    options.qSize = stArchiveData.qSize;
    options.qComressSize = stArchiveData.qComressSize;

    /***tar.7z格式压缩流程特殊处理***
     * 1、tar.7z本质上就是一个tar包压缩成7z包，类型依然是x-7z-compressed
     * 2、只针对7z里只有一个tar包的解压才做特殊处理，即直接解压出tar包内的文件
     * 3、对于7z里有多个文件或唯一文件不是tar包的情况，解压不做特殊处理
     * 4、后缀不为tar.7z,解压不做特殊处理
     */
    if (determineMimeType(strArchiveFullPath).name() == QLatin1String("application/x-7z-compressed")
            && strArchiveFullPath.endsWith(QLatin1String(".tar.7z"))) { // 是否为tar.7z后缀的7z压缩包
        if (1 == stArchiveData.mapFileEntry.size()
                && stArchiveData.mapFileEntry.first().strFileName.endsWith(".tar")) { // 7z里是否只有一个tar包
            options.bTar_7z = true;
        }
    }

    // 如果自动创建文件夹,解压时增加一层以压缩包名称命名的目录
    QString strAutoPath = getExtractPath(strArchiveFullPath);
    if (!strAutoPath.isEmpty()) {
        options.strTargetPath += QDir::separator() + strAutoPath;
    }

    m_stUnCompressParameter.strExtractPath = options.strTargetPath;

    // 调用解压函数
    if (ArchiveManager::get_instance()->extractFiles(strArchiveFullPath, QList<FileEntry>(), options)) {
        // 设置进度界面参数
        m_pProgressPage->setProgressType(PT_UnCompress);
        m_pProgressPage->setTotalSize(options.qSize);
        m_pProgressPage->setArchiveName(strArchiveFullPath);
        m_pProgressPage->restartTimer(); // 重启计时器
        m_ePageID = PI_UnCompressProgress;

        refreshPage();
    } /*else {
        // 无可用插件
        showErrorMessage(FI_Uncompress, EI_NoPlugin);
    }*/
}

void MainWindow::slotReceiveProgress(double dPercentage)
{
    qCDebug(appLog) << "Progress update:" << dPercentage << "%";
    if (Operation_SingleExtract == m_operationtype) { //提取删除操作使用小弹窗进度
        qCDebug(appLog) << "Single extract operation progress";
        //需要添加dPercentage < 100判断，否则会出现小文件提取进度对话框不会自动关闭
        if (!m_pProgressdialog->isVisible() && dPercentage < 100 && dPercentage > 0) {
            m_pProgressdialog->showDialog();
        }

        m_pProgressdialog->setProcess(dPercentage);
    } else if (Operation_Update_Comment == m_operationtype) { // 更新压缩包注释的进度
        qCDebug(appLog) << "Comment update operation progress";
        if (!m_commentProgressDialog->isVisible()) {
            m_commentProgressDialog->exec();
        }

        m_commentProgressDialog->setProgress(dPercentage);
    } else {
        qCDebug(appLog) << "Main operation progress";
        m_pProgressPage->setProgress(dPercentage);
    }
}

void MainWindow::slotReceiveCurFileName(const QString &strName)
{
    qCInfo(appLog) << strName;
    m_strCurrentName = strName;
    if (Operation_SingleExtract == m_operationtype) { //提取删除操作使用小弹窗进度
        m_pProgressdialog->setCurrentFile(strName);
    } else {
        m_pProgressPage->setCurrentFileName(strName);
    }
}

void MainWindow::slotReceiveFileWriteErrorName(const QString &strName)
{
    qCDebug(appLog) << "MainWindow::slotReceiveFileWriteErrorName" << strName;
    m_fileWriteErrorName = strName;
}

void MainWindow::slotQuery(Query *query)
{
    qCInfo(appLog) << " query->execute()";
    query->setParent(this);
    query->execute();
}

void MainWindow::Extract2PathFinish(const QString &msg)
{
    qCInfo(appLog) << "Extraction completed with message:" << msg;
    QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_success_30px.svg", QSize(30, 30));
    sendMessage(new CustomFloatingMessage(icon, msg, 1000, this));

    // 设置了自动打开文件夹处理流程
    if (m_pSettingDlg->isAutoOpen()) {
        if (nullptr == m_pDDesktopServicesThread) {
            m_pDDesktopServicesThread = new DDesktopServicesThread(this);
        }

        // 打开选中第一个提取的文件/文件夹
        if (m_stUnCompressParameter.listExractFiles.count() > 0)
            m_pDDesktopServicesThread->setOpenFiles(QStringList() << m_stUnCompressParameter.listExractFiles[0]);
        m_pDDesktopServicesThread->start();
    }
}

QString MainWindow::createTempPath()
{
    qCDebug(appLog) << "Creating temporary path";
    // 创建临时路径
    QTemporaryDir dir;
    QString strTempPath =  dir.path();
    strTempPath = strTempPath.remove(TEMPPATH);     // 移除/tmp
    qCDebug(appLog) << "Temporary path created:" << strTempPath;
    return strTempPath;
}

QString MainWindow::getExtractPath(const QString &strArchiveFullPath)
{
    qCDebug(appLog) << "Getting extract path for:" << strArchiveFullPath;
    QString strpath = "";
    // 根据是否自动创建文件夹获取解压最后一层路径
    if (m_pSettingDlg->isAutoCreatDir()) {
        QFileInfo info(strArchiveFullPath);
        strpath = UiTools::handleFileName(info.filePath());
        qCDebug(appLog) << "Auto-created extract path:" << strpath;
    }

    return strpath;
}

void MainWindow::handleJobNormalFinished(ArchiveJob::JobType eType, ErrorType eErrorType)
{
    qCDebug(appLog) << "Job finished, type:" << eType << ", error:" << eErrorType;
    switch (eType) {
    // 创建压缩包
    case ArchiveJob::JT_Create: {
        qCInfo(appLog) << "Compression job completed successfully";
        m_ePageID = PI_Success;
        showSuccessInfo(SI_Compress);   // 显示压缩成功
        
        // 删除文件监听定时器
        if (0 != m_iCompressedWatchTimerID) {
            qCDebug(appLog) << "Stopping file watch timer";
            killTimer(m_iCompressedWatchTimerID);
            m_iCompressedWatchTimerID = 0;
        }
        
        // 设置了压缩完成自动删除原文件
        if (m_pSettingDlg->isAutoDeleteFile()) {
            qCDebug(appLog) << "Auto-deleting original files after compression";
            deleteWhenJobFinish(ArchiveJob::JT_Create);
        }

        // 初始化文件服务
        if (nullptr == m_pDDesktopServicesThread) {
            qCDebug(appLog) << "Initializing desktop services thread";
            m_pDDesktopServicesThread = new DDesktopServicesThread(this);
        }

        // 设置需要查看的文件为压缩包
        QString name = m_stCompressParameter.bSplit ? 
            m_stCompressParameter.strArchiveName + ".001" : 
            m_stCompressParameter.strArchiveName;
        QString fullPath = m_stCompressParameter.strTargetPath + QDir::separator() + name;
        qCDebug(appLog) << "Setting archive file to open:" << fullPath;
        m_pDDesktopServicesThread->setOpenFiles(QStringList() << fullPath);

        // zip压缩包添加注释
        qCDebug(appLog) << "Adding archive comment";
        addArchiveComment();

        cleanupCompressAliasEntries();
    }
    break;
    // 批量创建压缩包
    case ArchiveJob::JT_BatchCreate: {
        qCInfo(appLog) << "Batch create job completed successfully";
        if (0 != m_iCompressedWatchTimerID) {
            qCDebug(appLog) << "Stopping file watch timer after batch compression";
            killTimer(m_iCompressedWatchTimerID);
            m_iCompressedWatchTimerID = 0;
        }
        m_ePageID = PI_Success;
        showSuccessInfo(SI_Compress);

        if (nullptr == m_pDDesktopServicesThread) {
            m_pDDesktopServicesThread = new DDesktopServicesThread(this);
        }
        m_pDDesktopServicesThread->setOpenFiles(m_listBatchSuccessPaths);

        cleanupCompressAliasEntries();
    }
    break;
    // 添加文件至压缩包
    case ArchiveJob::JT_Add: {
        qCInfo(appLog) << "File addition job completed";
        //拖拽追加成功后不需要刷新
        if (StartupType::ST_DragDropAdd != m_eStartupType) {
            qCDebug(appLog) << "Showing add success notification";
            QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_success_30px.svg", QSize(30, 30));
            sendMessage(new CustomFloatingMessage(icon, tr("Adding successful"), 1000, this));

            // 追加完成更新压缩包数据
            m_operationtype = Operation_UpdateData;
            qCDebug(appLog) << "Updating archive cache data";
            if (ArchiveManager::get_instance()->updateArchiveCacheData(m_stUpdateOptions)) {
                qCDebug(appLog) << "Starting loading animation";
                m_pLoadingPage->setDes(tr("Updating, please wait..."));
                m_pLoadingPage->startLoading();     // 开始加载
                m_ePageID = PI_Loading;
            } else {
                qCWarning(appLog) << "No available plugin for update";
                showErrorMessage(FI_Add, EI_NoPlugin);
            }
        } else {
            qCDebug(appLog) << "Drag drop add completed, showing success";
            m_ePageID = PI_Success;
            showSuccessInfo(SI_Compress);   // 显示压缩成功
        }
    }
    break;
    // 加载压缩包数据
    case ArchiveJob::JT_Load: {
        qCInfo(appLog) << "加载结束";
        m_pLoadingPage->stopLoading();

        // 判断压缩包是否有数据
        if (DataManager::get_instance().archiveData().listRootEntry.count() == 0) {
            // 回到首页
            m_ePageID = PI_Home;
            m_pMainWidget->setCurrentIndex(0);
            resetMainwindow();
            // 提示用户无数据
            TipDialog dialog(this);
            dialog.showDialog(tr("No data in it"), tr("OK", "button"), DDialog::ButtonNormal);
        } else {
            // 有数据的情况下切换到解压列表界面，刷新数据
            m_ePageID = PI_UnCompress;
            m_pUnCompressPage->refreshArchiveData();
        }
    }
    break;
    // 批量解压
    case ArchiveJob::JT_BatchExtract:
    // 解压
    case ArchiveJob::JT_StepExtract:
    case ArchiveJob::JT_Extract: {
        if (Archive_OperationType::Operation_SingleExtract == m_operationtype) {
            qCInfo(appLog) << "提取结束";
            m_ePageID = PI_UnCompress;
            Extract2PathFinish(tr("Extraction successful", "提取成功")); //提取成功
            m_pProgressdialog->setFinished();
        } else {
            qCInfo(appLog) << "解压结束";
            ArchiveData stArchiveData = DataManager::get_instance().archiveData();

            if (stArchiveData.listRootEntry.count() == 0) {
                // 压缩包无数据的情况下，跳转到错误界面，提示解压失败，无数据
                m_ePageID = PI_Failure;
                showErrorMessage(FI_Uncompress, EI_ArchiveNoData);
            } else {
                // 正常解压完成的情况，解压成功
                m_ePageID = PI_Success;
                showSuccessInfo(SI_UnCompress, eErrorType);

                // 初始化服务
                if (nullptr == m_pDDesktopServicesThread) {
                    m_pDDesktopServicesThread = new DDesktopServicesThread(this);
                }

                if (m_stUnCompressParameter.bBatch) {
                    // 批量解压
                    QStringList listFiles;
                    QString strFile = m_stUnCompressParameter.strExtractPath;
                    if (m_pSettingDlg->isAutoCreatDir()) {
                        // 自动创建文件夹的情况下显示创建的文件夹内容
                        for (int i = 0; i < m_stUnCompressParameter.listBatchFiles.count(); ++i) {
                            listFiles << m_stUnCompressParameter.strExtractPath + QDir::separator() + UiTools::handleFileName(m_stUnCompressParameter.listBatchFiles[i]);
                        }
                    } else {
                        // 未自动创建文件夹的情况下，显示每个压缩包解压出的第一个文件
                        for (int i = 0; i < stArchiveData.listRootEntry.count(); ++i) {
                            listFiles << m_stUnCompressParameter.strExtractPath + QDir::separator() + stArchiveData.listRootEntry[i].strFullPath;
                            qCInfo(appLog) << "**********" << m_stUnCompressParameter.strExtractPath + QDir::separator() + stArchiveData.listRootEntry[i].strFullPath;
                        }
                    }
                    // 设置最终需要打开的文件
                    m_pDDesktopServicesThread->setOpenFiles(listFiles);
                } else {
                    // 单压缩包解压
                    QString strFile = m_stUnCompressParameter.strExtractPath;
                    // 未自动创建文件夹且有解压出数据的情况
                    if (!m_pSettingDlg->isAutoCreatDir() && stArchiveData.listRootEntry.count() > 0)
                        strFile += QDir::separator() + stArchiveData.listRootEntry[0].strFullPath;
                    // 设置最终需要打开的文件
                    qCInfo(appLog) << "单压缩包解压 设置最终需要打开的文件*********************" << strFile;
                    m_pDDesktopServicesThread->setOpenFiles(QStringList() << strFile);
                }

                // 设置了自动打开文件夹
                if (m_pSettingDlg->isAutoOpen()) {
                    m_pDDesktopServicesThread->start();
                }

                // 设置了解压完成自动删除原压缩包
                if (m_pSettingDlg->isAutoDeleteArchive() == AUTO_DELETE_ALWAYS) {
                    // 总是自动删除原压缩包
                    deleteWhenJobFinish(ArchiveJob::JT_Extract);
                } else if (m_pSettingDlg->isAutoDeleteArchive() == AUTO_DELETE_ASK) {
                    // 创建询问删除对话框
                    SimpleQueryDialog dialog(this);
                    int iResult = dialog.showDialog(tr("Do you want to delete the archive?"), tr("Cancel", "button"), DDialog::ButtonNormal, tr("Confirm", "button"), DDialog::ButtonRecommend);
                    // 点击确认时，删除原压缩包
                    if (QDialog::Accepted == iResult) {
                        deleteWhenJobFinish(ArchiveJob::JT_Extract);
                    }
                }

                if (StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType) {
                    m_operationtype = Operation_NULL;   // 首先将操作置空，防止关闭时提示有任务进行
                    // 右键解压到当前文件夹，关闭界面（延时100ms，显示明了）
                    delayQuitApp();
                }
            }
        }
    }
    break;
// 删除
    case ArchiveJob::JT_Delete:
	{
        qCInfo(appLog) << "删除结束";
        // 追加完成更新压缩包数据
        m_operationtype = Operation_UpdateData;
        if (ArchiveManager::get_instance()->updateArchiveCacheData(m_stUpdateOptions)) {
            // 开始更新
            m_pLoadingPage->setDes(tr("Updating, please wait..."));
            m_pLoadingPage->startLoading();
            m_ePageID = PI_Loading;
        } else {
            // 无可用插件
            showErrorMessage(FI_Delete, EI_NoPlugin);
        }
    }
    break;
    case ArchiveJob::JT_Rename:
    {
        qCInfo(appLog) << "Rename end!";
        // 追加完成更新压缩包数据
        m_operationtype = Operation_UpdateData;
        if (ArchiveManager::get_instance()->updateArchiveCacheData(m_stUpdateOptions)) {
            // 开始更新
            m_pLoadingPage->setDes(tr("Updating, please wait..."));
            m_pLoadingPage->startLoading();
            m_ePageID = PI_Loading;
        } else {
            // 无可用插件
            showErrorMessage(FI_Rename, EI_NoPlugin);
        }
    }
    break;
// 打开
    case ArchiveJob::JT_Open: {
        qCInfo(appLog) << "打开结束";
        // 若压缩包文件可更改，打开文件之后对文件进行监控
        // 非分卷的rar可以进行格式转换
        if ((m_stUnCompressParameter.bModifiable) ||
                ((UnCompressParameter::ST_No == m_stUnCompressParameter.eSplitVolume)
                 && (determineMimeType(m_stUnCompressParameter.strFullPath).name() == "application/vnd.rar"))) {
            // 打开成功之后添加当前打开文件至文件监控中
            m_pOpenFileWatcher->addCurOpenWatchFile();
            m_pOpenFileWatcher->setCurFilePassword(ArchiveManager::get_instance()->getCurFilePassword());
        }

        m_ePageID = PI_UnCompress;
        m_pLoadingPage->stopLoading();      // 停止更新
    }
    break;
// 格式转换
    case ArchiveJob::JT_Convert: {
        m_ePageID = PI_Success;
        showSuccessInfo(SI_Convert);   // 显示压缩成功
    }
    break;
// 追加/删除更新
    case ArchiveJob::JT_Update: {
        qCInfo(appLog) << "更新结束";
        m_pLoadingPage->stopLoading();      // 停止更新

        if (DataManager::get_instance().archiveData().listRootEntry.count() == 0) {
            QFile::remove(m_stUnCompressParameter.strFullPath); // 删除原始压缩包
            m_pUnCompressPage->clear(); // 清空解压界面
            // 压缩包数据为空时，回到首页，且删除原始压缩包
            resetMainwindow();
            m_ePageID = PI_Home;
        } else {
            // 刷新解压列表数据
            m_ePageID = PI_UnCompress;
            m_pUnCompressPage->refreshDataByCurrentPathChanged();
        }
    }
    break;
// 更新压缩包注释
    case ArchiveJob::JT_Comment: {
        if (Operation_Update_Comment == m_operationtype) {
            qCInfo(appLog) << "更新注释结束";
            m_commentProgressDialog->setFinished();
        } else { /* if (Operation_Add_Comment == m_operationtype)*/ // creatjob结束的时候工作类型已经置为Operation_NULL
            qCInfo(appLog) << "添加zip注释结束";
            m_ePageID = PI_Success;
            showSuccessInfo(SI_Compress);   // 显示压缩成功
        }
    }
    break;
    default:
        break;
    }
}

void MainWindow::handleJobCancelFinished(ArchiveJob::JobType eType)
{
    switch (eType) {
    // 创建压缩包
    case ArchiveJob::JT_Create: {
        if (StartupType::ST_Compresstozip7z == m_eStartupType) { // 右键快捷压缩不需要返回到界面，应该直接关闭
            // 避免重复提示停止任务
            m_operationtype = Operation_NULL;
            // 直接关闭应用
            close();
        } else {
            m_ePageID = PI_Compress;
        }
        cleanupCompressAliasEntries();
    }
    break;
    // 批量创建压缩包
    case ArchiveJob::JT_BatchCreate: {
        // 不在此处调用 close()，由 slotJobFinished 末尾的 auto-close 逻辑统一处理
        // 避免 close() 与 delayQuitApp() 重复触发退出
        if (0 != m_iCompressedWatchTimerID) {
            killTimer(m_iCompressedWatchTimerID);
            m_iCompressedWatchTimerID = 0;
        }
        if (StartupType::ST_Compresstozip7z != m_eStartupType) {
            m_ePageID = PI_Compress;
        }
        cleanupCompressAliasEntries();
    }
    break;
    // 添加文件至压缩包
    case ArchiveJob::JT_Add: {
        //拖拽追加取消后不需要返回列表界面
        if (StartupType::ST_DragDropAdd != m_eStartupType) {
            m_ePageID = PI_UnCompress;
            QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_success_30px.svg", QSize(30, 30));
            sendMessage(new CustomFloatingMessage(icon, tr("Adding canceled"), 1000, this));
        } else {
            // 避免重复提示停止任务
            m_operationtype = Operation_NULL;
            // 直接关闭应用
            close();
        }
    }
    break;
    // 打开压缩包
    case ArchiveJob::JT_Load: {
        m_ePageID = PI_Home;
    }
    break;
    // 批量解压
    case ArchiveJob::JT_BatchExtract:
    // 解压
    case ArchiveJob::JT_StepExtract:
    case ArchiveJob::JT_Extract: {
        if (Archive_OperationType::Operation_SingleExtract == m_operationtype) {
            QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_success_30px.svg", QSize(30, 30));
            sendMessage(new CustomFloatingMessage(icon, tr("Extraction canceled", "取消提取"), 1000, this));
            if (m_pProgressdialog->isVisible()) {
                m_pProgressdialog->setFinished();
            }
        } else {
            if (StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType) {
                // 避免重复提示停止任务
                m_operationtype = Operation_NULL;
                // 直接关闭应用
                close();
            } else {
                // 切换到解压列表界面，再执行相关操作
                m_ePageID = PI_UnCompress;
            }
        }
    }
    break;
    // 删除
    case ArchiveJob::JT_Delete: {
        m_ePageID = PI_UnCompress;
    }
    break;
    case ArchiveJob::JT_Open: {
        m_ePageID = PI_UnCompress;
    }
    break;
    // 转换
    case ArchiveJob::JT_Convert: {
        m_ePageID = PI_UnCompress;
    }
    break;
    default:
        break;
    }
}

void MainWindow::handleJobErrorFinished(ArchiveJob::JobType eJobType, ErrorType eErrorType)
{
    switch (eJobType) {
    // 创建压缩包错误
    case ArchiveJob::JT_Create: {
        // 删除文件监听定时器
        if (0 != m_iCompressedWatchTimerID) {
            killTimer(m_iCompressedWatchTimerID);
            m_iCompressedWatchTimerID = 0;
        }

        switch (eErrorType) {
        case ET_InsufficientDiskSpace: {
            showErrorMessage(FI_Compress, EI_InsufficientDiskSpace, true);
            break;
        }
        // 文件名过长
        case ET_LongNameError:
            showErrorMessage(FI_Compress, EI_LongFileName, true);
            break;
        // 分卷已存在
        case ET_ExistVolume:
            showErrorMessage(FI_Compress, EI_ExistVolume, true);
            break;
        // ftp目录不支持seek操作
        case ET_FileSeekError:
            showErrorMessage(FI_Compress, EI_FileSeekError, true);
            break;
        default: {
            showErrorMessage(FI_Compress, EI_CreatArchiveFailed, true);
            break;
        }
        }
        cleanupCompressAliasEntries();
    }
    break;
    // 批量创建压缩包错误（部分失败）
    case ArchiveJob::JT_BatchCreate: {
        if (0 != m_iCompressedWatchTimerID) {
            qCDebug(appLog) << "Stopping file watch timer after batch compression failure";
            killTimer(m_iCompressedWatchTimerID);
            m_iCompressedWatchTimerID = 0;
        }
        showBatchFailurePage(m_iBatchSuccessCount, m_listBatchFailedItems,
                             m_listBatchFailedReasons,
                             StartupType::ST_Compresstozip7z == m_eStartupType);
    }
    break;
    // 压缩包追加文件错误
    case ArchiveJob::JT_Add: {
        //拖拽追加失败后需要跳转到失败界面，
        if (StartupType::ST_DragDropAdd != m_eStartupType) {
            m_ePageID = PI_UnCompress;
            QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_fail_128px.svg", QSize(30, 30));
            switch (eErrorType) {
            // 密码错误
            case ET_WrongPassword: {
                sendMessage(new CustomFloatingMessage(icon, tr("Wrong password"), 1000, this));
                break;
            }
            default: {
                sendMessage(new CustomFloatingMessage(icon, tr("Adding failed"), 1000, this));
                break;
            }
            }
        } else {
            switch (eErrorType) {
            // 密码错误
            case ET_WrongPassword: {
                showErrorMessage(FI_Uncompress, EI_WrongPassword, true);
                break;
            }
            // 文件名过长
            case ET_LongNameError:
                showErrorMessage(FI_Uncompress, EI_LongFileName);
                break;
            default: {
                showErrorMessage(FI_Uncompress, EI_ArchiveDamaged);
                break;
            }
            }
        }
    }
    break;
    // 加载压缩包错误
    case ArchiveJob::JT_Load: {
        switch (eErrorType) {
        // 压缩包损坏
        case ET_ArchiveDamaged:
            showErrorMessage(FI_Load, EI_ArchiveDamaged);
            break;
        // 密码错误
        case ET_WrongPassword:
            showErrorMessage(FI_Load, EI_WrongPassword, true);
            break;
        // ftp目录不支持seek操作
        case ET_FileSeekError:
            showErrorMessage(FI_Load, EI_FileSeekError);
            break;
        default:
            showErrorMessage(FI_Load, EI_ArchiveDamaged);
            break;
        }
    }
    break;
    // 解压错误
    case ArchiveJob::JT_StepExtract:
    case ArchiveJob::JT_Extract: {
        if (Archive_OperationType::Operation_SingleExtract == m_operationtype) {
            QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_fail_128px.svg", QSize(30, 30));

            if (m_pProgressdialog->isVisible()) {
                m_pProgressdialog->setFinished();
            }

            // 提取出错
            switch (eErrorType) {
            case ET_LongNameError: {
                sendMessage(new CustomFloatingMessage(icon, tr("Extraction failed: the file name is too long"), 1000, this));
                break;
            }
            default:
                break;
            }

#if 0 // 提取失败详细提示
            // 提取出错
            switch (eErrorType) {
            // 压缩包损坏
            case ET_ArchiveDamaged : {
                sendMessage(new CustomFloatingMessage(icon, tr("The archive is damaged"), 1000, this));
                break;
            }
            // 密码错误
            case ET_WrongPassword: {
                sendMessage(new CustomFloatingMessage(icon, tr("Wrong password"), 1000, this));
                break;
            }
            // 文件名过长
            case ET_LongNameError: {
                sendMessage(new CustomFloatingMessage(icon, tr("File name too long"), 1000, this));
                break;
            }
            // 创建文件失败
            case ET_FileWriteError: {
                sendMessage(new CustomFloatingMessage(icon, tr("Failed to create \"%1\"").arg(UiTools::toShortString(m_fileWriteErrorName)), 1000, this));
                break;
            }
            default:
                break;
            }
#endif
//            sendMessage(new CustomFloatingMessage(icon, tr("Extraction failed", "提取失败"), 1000, this)); // 提取失败提示
        } else {
            // 解压出错
            switch (eErrorType) {
            // 压缩包损坏
            case ET_ArchiveDamaged :
                showErrorMessage(FI_Uncompress, EI_ArchiveDamaged,
                                 !(StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType));
                break;
            // 密码错误
            case ET_WrongPassword:
                showErrorMessage(FI_Uncompress, EI_WrongPassword,
                                 !(StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType));
                break;
            // 文件名过长
            case ET_LongNameError:
                showErrorMessage(FI_Uncompress, EI_LongFileName,
                                 !(StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType));
                break;
            // 创建文件失败
            case ET_FileWriteError:
                showErrorMessage(FI_Uncompress, EI_CreatFileFailed,
                                 !(StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType));
                break;
            case ET_MissingVolume:
                showErrorMessage(FI_Uncompress, EI_ArchiveMissingVolume,
                                 !(StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType));
                break;
            case ET_InsufficientDiskSpace: {
                showErrorMessage(FI_Uncompress, EI_InsufficientDiskSpace,
                                 !(StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType));
                break;
            }
            // ftp目录不支持seek操作
            case ET_FileSeekError:
                showErrorMessage(FI_Uncompress, EI_FileSeekError);
                break;
            case ET_PluginError: {
                // 无可用插件
                showErrorMessage(FI_Uncompress, EI_NoPlugin);
                break;
            }
            default:
                showErrorMessage(FI_Uncompress, EI_ArchiveDamaged);
                break;
            }
        }
    }
    break;
    // 删除错误
    case ArchiveJob::JT_Delete: {
        m_ePageID = PI_UnCompress;
#if 0 // 删除错误提示暂时不需要
        QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_fail_128px.svg", QSize(30, 30));
        switch (eErrorType) {
        // 压缩包损坏
        case ET_ArchiveDamaged : {
            sendMessage(new CustomFloatingMessage(icon, tr("The archive is damaged"), 1000, this));
            break;
        }
        // 密码错误
        case ET_WrongPassword: {
            sendMessage(new CustomFloatingMessage(icon, tr("Wrong password"), 1000, this));
            break;
        }
        default:
//            sendMessage(new CustomFloatingMessage(icon, tr("Delete failed"), 1000, this));
            break;
        }
#endif
    }
    break;
    // 批量解压错误
    case ArchiveJob::JT_BatchExtract: {
        switch (eErrorType) {
        // 压缩包损坏
        case ET_ArchiveDamaged :
            showErrorMessage(FI_Uncompress, EI_ArchiveDamaged,
                             !(StartupType::ST_ExtractHere == m_eStartupType/* || StartupType::SST_Extractto == m_eStartupType*/));
            break;
        // 密码错误
        case ET_WrongPassword:
            showErrorMessage(FI_Uncompress, EI_WrongPassword,
                             !(StartupType::ST_ExtractHere == m_eStartupType/* || StartupType::SST_Extractto == m_eStartupType*/));
            break;
        // 文件名过长
        case ET_LongNameError:
            showErrorMessage(FI_Uncompress, EI_LongFileName,
                             !(StartupType::ST_ExtractHere == m_eStartupType/* || StartupType::SST_Extractto == m_eStartupType*/));
            break;
        // 创建文件失败
        case ET_FileWriteError:
            showErrorMessage(FI_Uncompress, EI_CreatFileFailed,
                             !(StartupType::ST_ExtractHere == m_eStartupType/* || StartupType::SST_Extractto == m_eStartupType*/));
            break;
        case ET_InsufficientDiskSpace: {
            showErrorMessage(FI_Uncompress, EI_InsufficientDiskSpace,
                             !(StartupType::ST_ExtractHere == m_eStartupType/* || StartupType::SST_Extractto == m_eStartupType*/));
            break;
        }
        case ET_PluginError: {
            // 无可用插件
            showErrorMessage(FI_Uncompress, EI_NoPlugin);
            break;
        }
        default:
            showErrorMessage(FI_Uncompress, EI_ArchiveDamaged);
            break;
        }
    }
    break;
    // 打开压缩包中的文件错误
    case ArchiveJob::JT_Open:
        if (Archive_OperationType::Operation_TempExtract_Open == m_operationtype) {
            m_ePageID = PI_UnCompress;
            QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_fail_128px.svg", QSize(30, 30));
            if (ET_WrongPassword == eErrorType) { // 打开压缩包中文件密码错误
                sendMessage(new CustomFloatingMessage(icon, tr("Wrong password"), 1000, this));
            } else if (ET_LongNameError == eErrorType) {
                sendMessage(new CustomFloatingMessage(icon, tr("Open failed: the file name is too long"), 1000, this));
            }
        }
        break;
    // 转换错误
    case ArchiveJob::JT_Convert:
        showErrorMessage(FI_Convert, EI_LongFileName);
        break;
    // 更新压缩包数据错误
    case ArchiveJob::JT_Update:

        break;
    // 更新压缩包注释错误
    case ArchiveJob::JT_Comment: {
        m_commentProgressDialog->setFinished();
        QIcon icon = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_fail_128px.svg", QSize(30, 30));
        sendMessage(new CustomFloatingMessage(icon, tr("Failed to update comment"), 1000, this));
    }
    break;
    default:
        break;
    }
}

void MainWindow::addFiles2Archive(const QStringList &listFiles, const QString &strPassword)
{
    // 没有需要追加的文件时，直接返回，防止出现追加根目录的现象
    if (listFiles.isEmpty())
        return;


    qCInfo(appLog) << "向压缩包中添加文件";

    QString strArchiveFullPath = m_pUnCompressPage->archiveFullPath();  // 获取压缩包全路径    CompressOptions options;
    QList<FileEntry> listEntry;
    CompressOptions options;
    options.strDestination = m_pUnCompressPage->getCurPath();   // 获取追加目录
    options.strPassword = strPassword;
    ArchiveData &stArchiveData = DataManager::get_instance().archiveData();
    options.qTotalSize = stArchiveData.qSize; // 原压缩包内文件总大小，供libarchive追加进度使用

    // 构建压缩文件数据
    foreach (QString strFile, listFiles) {
        FileEntry stFileEntry;
        stFileEntry.strFullPath = strFile;
        if (!QFileInfo(strFile).isDir()) {
            stFileEntry.qSize = QFileInfo(strFile).size(); // 原文件大小，供libarchive追加进度使用
        }

        listEntry.push_back(stFileEntry);
    }

    // 切换进度界面
    m_pProgressPage->setProgressType(PT_CompressAdd);
    m_pProgressPage->setArchiveName(strArchiveFullPath);
    m_operationtype = Operation_Add;
    m_ePageID = PI_AddCompressProgress;
    m_pProgressPage->setPushButtonCheckable(false, false);
    refreshPage();

    // 计算大小
    if (nullptr != m_mywork) {
        m_mywork->deleteLater();
        m_mywork = nullptr;
    }
    m_mywork = new CalculateSizeThread(listFiles, m_stUnCompressParameter.strFullPath, listEntry, options, this);
    connect(m_mywork, &CalculateSizeThread::signalFinishCalculateSize, this, &MainWindow::slotFinishCalculateSize);
    connect(m_mywork, &CalculateSizeThread::signalError, this, &MainWindow::slotCheckFinished);
    m_mywork->start();
}

void MainWindow::resetMainwindow()
{
    qCDebug(appLog) << "Resetting main window state";
#ifdef __aarch64__
    maxFileSize_ = 0;
#endif

    cleanupCompressAliasEntries();

    if (0 != m_iCompressedWatchTimerID) {
        killTimer(m_iCompressedWatchTimerID);
        m_iCompressedWatchTimerID = 0;
    }
    m_ePageID = PI_Home;
    m_operationtype = Operation_NULL;   // 重置操作类型
    qCDebug(appLog) << "Resetting progress page";
    m_pProgressPage->resetProgress();   // 重置进度
    m_pOpenFileWatcher->reset();

    // 重置数据
    qCDebug(appLog) << "Resetting all data structures";
    m_stUpdateOptions = UpdateOptions();
    m_stCompressParameter = CompressParameter();
    m_stUnCompressParameter = UnCompressParameter();
    m_stBatchCreateParam = BatchCreateParam();
    m_iBatchSuccessCount = 0;
    m_iBatchFailedCount = 0;
    m_listBatchFailedItems.clear();
    m_listBatchFailedReasons.clear();
    m_listBatchSuccessPaths.clear();
    m_comment.clear();
    m_isFirstViewComment = true;
    m_strFinalConvertFile.clear();
    m_eStartupType = StartupType::ST_Normal;

    // 清空压缩包监听数据
    qCDebug(appLog) << "Clearing file watcher";
    SAFE_DELETE_ELE(m_pFileWatcher);
}

void MainWindow::deleteWhenJobFinish(ArchiveJob::JobType eType)
{
    qCDebug(appLog) << "Processing post-job cleanup for job type:" << eType;
    switch (eType) {
    // 压缩完成删除原文件
    case ArchiveJob::JT_Create: {
        qCInfo(appLog) << "Deleting original files after compression";
        QStringList listCompressFiles = (m_eStartupType == StartupType::ST_Compresstozip7z) ? m_stCompressParameter.listCompressFiles : m_pCompressPage->compressFiles(); // 获取所有压缩文件

        for (int i = 0; i < listCompressFiles.count(); ++i) {
            QFileInfo file(listCompressFiles[i]);
            if (file.exists()) {
                qCDebug(appLog) << "Deleting file:" << listCompressFiles[i];
                // 删除文件
                if (file.isDir()) {
                    qCDebug(appLog) << "Recursively removing directory:" << listCompressFiles[i];
                    QDir dir(listCompressFiles[i]);
                    dir.removeRecursively();
                } else {
                    qCDebug(appLog) << "Removing file:" << listCompressFiles[i];
                    QFile fi(listCompressFiles[i]);
                    fi.remove();
                }
            }
        }
    }
    break;
    // 压缩完成删除原压缩包
    case ArchiveJob::JT_Extract: {
        qCInfo(appLog) << "Deleting original archive after extraction";
        QStringList listArchivePath;

        if (StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType) { // 右键快捷解压
            if (m_stUnCompressParameter.bBatch) {   // 批量删除
                qCDebug(appLog) << "Batch deleting archives";
                listArchivePath = m_stUnCompressParameter.listBatchFiles;
            } else {    // 单个压缩包
                qCDebug(appLog) << "Deleting single archive";
                listArchivePath << m_stUnCompressParameter.strFullPath;
            }
        } else {    // 打开解压
            qCDebug(appLog) << "Deleting opened archive";
            listArchivePath << m_pUnCompressPage->archiveFullPath();
        }

        for (int i = 0; i < listArchivePath.count(); ++i) {
            // 获取压缩包全路径
            QFile file(listArchivePath[i]);
            // 若压缩包存在，删除文件
            if (file.exists()) {
                qCDebug(appLog) << "Removing archive file:" << listArchivePath[i];
                file.remove();
            }
        }
    }
    break;
    default:
        qCDebug(appLog) << "No cleanup required for job type:" << eType;
        break;
    }
}

void MainWindow::ConstructAddOptions(const QStringList &files)
{
    foreach (QString file, files) {
        QFileInfo fileInfo(file);

        FileEntry entry;
        entry.strFullPath = fileInfo.filePath();    // 文件全路径
        entry.strFileName = fileInfo.fileName();    // 文件名
        entry.isDirectory = fileInfo.isDir();   // 是否是文件夹
        entry.qSize = fileInfo.size();   // 大小
#if QT_VERSION < QT_VERSION_CHECK(6 ,0, 0)
        entry.uLastModifiedTime = fileInfo.lastModified().toTime_t();   // 最后一次修改时间
#else
        entry.uLastModifiedTime = fileInfo.lastModified().toSecsSinceEpoch();   // 最后一次修改时间
#endif

        m_stUpdateOptions.listEntry << entry;

        if (!entry.isDirectory) {  // 如果为文件，直接获取大小
            qint64 curFileSize = entry.qSize;
            m_stUpdateOptions.qSize += curFileSize;
        } else {    // 如果是文件夹，递归获取所有子文件大小总和
#if QT_VERSION < QT_VERSION_CHECK(6 ,0, 0)
            QtConcurrent::run(this, &MainWindow::ConstructAddOptionsByThread, file);
#else
            QtConcurrent::run([this, file]() {
                ConstructAddOptionsByThread(file);
            });
#endif
        }
    }

    // 等待线程池结束
    QThreadPool::globalInstance()->waitForDone();
}

void MainWindow::ConstructAddOptionsByThread(const QString &path)
{
    QDir dir(path);
    if (!dir.exists())
        return;
    // 获得文件夹中的文件列表
    QFileInfoList list = dir.entryInfoList(QDir::AllEntries | QDir::System
                                           | QDir::NoDotAndDotDot | QDir::Hidden);

    for (int i = 0; i < list.count(); ++i) {
        QFileInfo fileInfo = list.at(i);

        FileEntry entry;
        entry.strFullPath = fileInfo.filePath();    // 文件全路径
        entry.strFileName = fileInfo.fileName();    // 文件名
        entry.isDirectory = fileInfo.isDir();   // 是否是文件夹
        entry.qSize = fileInfo.size();   // 大小
#if QT_VERSION < QT_VERSION_CHECK(6 ,0, 0)
        entry.uLastModifiedTime = fileInfo.lastModified().toTime_t();   // 最后一次修改时间
#else
        entry.uLastModifiedTime = fileInfo.lastModified().toSecsSinceEpoch();   // 最后一次修改时间
#endif

        if (entry.isDirectory) {
            mutex.lock();
            m_stUpdateOptions.listEntry << entry;
            mutex.unlock();
            // 如果是文件夹 则将此文件夹放入线程池中进行计算
#if QT_VERSION < QT_VERSION_CHECK(6 ,0, 0)
            QtConcurrent::run(this, &MainWindow::ConstructAddOptionsByThread, entry.strFullPath);
#else
            QtConcurrent::run([this, entry]() {
                ConstructAddOptionsByThread(entry.strFullPath);
            });
#endif
        } else {
            mutex.lock();
            // 如果是文件则直接计算大小
            m_stUpdateOptions.qSize += entry.qSize;
            m_stUpdateOptions.listEntry << entry;
            mutex.unlock();
        }
    }
}

bool MainWindow::prepareCompressAliasEntries(QList<FileEntry> &listEntry)
{
    m_needCleanupCompressAlias = false;
    m_strCompressAliasRoot.clear();

    bool hasAlias = false;
    QString aliasRoot;

    for (FileEntry &entry : listEntry) {
        if (entry.strAlias.isEmpty()) {
            continue;
        }

        if (entry.strFullPath.isEmpty()) {
            continue;
        }

        if (!hasAlias) {
            const QString baseDir = TEMPPATH + QDir::separator() + m_strProcessID + QDir::separator() + "compress_alias";
            if (!QDir().mkpath(baseDir)) {
                showWarningDialog(tr("Failed to create temporary directory, please check and try again."));
                return false;
            }
            aliasRoot = baseDir + QDir::separator() + QUuid::createUuid().toString(QUuid::WithoutBraces);
            if (!QDir().mkpath(aliasRoot)) {
                showWarningDialog(tr("Failed to create temporary directory, please check and try again."));
                return false;
            }
        }

        const QString aliasName = entry.strAlias;
        const QString targetPath = aliasRoot + QDir::separator() + aliasName;
        // cleanPath 去掉尾部分隔符，否则 QFileInfo 对 "link/" 不会识别为符号链接
        const QFileInfo sourceInfo(QDir::cleanPath(entry.strFullPath));

        if (sourceInfo.isSymLink()) {
            // 顶层符号链接只重建链接条目，不跟随目标复制目录树或文件内容
            const QString strLinkTarget = sourceInfo.symLinkTarget();
            QFile::remove(targetPath);
            if (strLinkTarget.isEmpty() || !QFile::link(strLinkTarget, targetPath)) {
                showWarningDialog(tr("Failed to prepare renamed item \"%1\" for compression, please check permissions and available space.")
                                  .arg(aliasName));
                if (!aliasRoot.isEmpty()) {
                    QDir(aliasRoot).removeRecursively();
                }
                return false;
            }
        } else if (sourceInfo.isDir()) {
            QDir(targetPath).removeRecursively();
            if (!copyDirectoryRecursively(entry.strFullPath, targetPath)) {
                showWarningDialog(tr("Failed to prepare renamed item \"%1\" for compression, please check permissions and available space.")
                                  .arg(aliasName));
                if (!aliasRoot.isEmpty()) {
                    QDir(aliasRoot).removeRecursively();
                }
                return false;
            }
        } else {
            QFile::remove(targetPath);
            if (!QFile::copy(entry.strFullPath, targetPath)) {
                showWarningDialog(tr("Failed to prepare renamed item \"%1\" for compression, please check permissions and available space.")
                                  .arg(aliasName));
                if (!aliasRoot.isEmpty()) {
                    QDir(aliasRoot).removeRecursively();
                }
                return false;
            }
        }

        entry.strFullPath = targetPath;
        entry.strAlias.clear();
        hasAlias = true;
    }

    if (hasAlias) {
        m_strCompressAliasRoot = aliasRoot;
        m_needCleanupCompressAlias = true;
    } else {
        m_strCompressAliasRoot.clear();
        m_needCleanupCompressAlias = false;
    }

    return true;
}

void MainWindow::cleanupCompressAliasEntries()
{
    if (m_strCompressAliasRoot.isEmpty()) {
        m_needCleanupCompressAlias = false;
        return;
    }

    QDir aliasRoot(m_strCompressAliasRoot);
    if (aliasRoot.exists()) {
        aliasRoot.removeRecursively();
    }
    m_strCompressAliasRoot.clear();
    m_needCleanupCompressAlias = false;
}

void MainWindow::showSuccessInfo(SuccessInfo eSuccessInfo, ErrorType eErrorType)
{
    m_pSuccessPage->setSuccessType(eSuccessInfo);
    m_pSuccessPage->setDetail("");

    switch (eSuccessInfo) {
    // 压缩成功
    case SI_Compress:
        m_pSuccessPage->setSuccessDes(tr("Compression successful"));
        break;
    // 解压成功
    case SI_UnCompress:
        m_pSuccessPage->setSuccessDes(tr("Extraction successful", "解压成功"));
        if (eErrorType == ET_LongNameError) {
            m_pSuccessPage->setDetail(tr("The file name is too long, so the first 60 characters have been intercepted as the file name."));
        }
        break;
    case SI_Convert:
        m_pSuccessPage->setSuccessDes(tr("Conversion successful"));
        break;
    }
}

void MainWindow::showErrorMessage(FailureInfo fFailureInfo, ErrorInfo eErrorInfo, bool bShowRetry)
{
    m_operationtype = Operation_NULL;   // 重置操作类型
    m_pFailurePage->setRetryEnable(bShowRetry);     // 设置重试按钮是否可用
    m_pFailurePage->setFailureInfo(fFailureInfo);   // 设置失败信息

    switch (fFailureInfo) {
    // 压缩失败
    case FI_Compress: {
        m_pFailurePage->setFailuerDes(tr("Compression failed"));
        switch (eErrorInfo) {
        case EI_NoPlugin: {
            m_pFailurePage->setFailureDetail(tr("Plugin error"));
        }
        break;
        case EI_CreatArchiveFailed: {
            m_pFailurePage->setFailureDetail(tr("Failed to create file"));
        }
        break;
        case EI_InsufficientDiskSpace: {
            m_pFailurePage->setFailureDetail(tr("Insufficient disk space"));
        }
        break;
        case EI_ExistVolume: {
            m_pFailurePage->setFailureDetail(tr("The compressed volumes already exist"));
        }
        break;
        case EI_FileSeekError: {
            m_pFailurePage->setFailureDetail(tr("No compression support in current directory. Download the files to a local device."));
        }
            break;
        case EI_LongFileName: {
            m_pFailurePage->setFailureDetail(tr("The file name is too long. Keep the name within 60 characters please."));
        }
            break;
        default:
            break;
        }
    }
    break;
    // 加载失败
    case FI_Load: {
        m_pLoadingPage->stopLoading();
        m_pFailurePage->setFailuerDes(tr("Open failed"));
        switch (eErrorInfo) {
        case EI_NoPlugin: {
            m_pFailurePage->setFailureDetail(tr("Plugin error"));
        }
        break;
        case EI_ArchiveDamaged: {
            m_pFailurePage->setFailureDetail(tr("The archive is damaged"));
        }
        break;
        case EI_WrongPassword: {
            m_pFailurePage->setFailureDetail(tr("Wrong password"));
        }
        break;
        case EI_ArchiveMissingVolume: {
            m_pFailurePage->setFailureDetail(tr("Some volumes are missing"));
        }
        break;
        case EI_FileSeekError: {
            m_pFailurePage->setFailureDetail(tr("Can't open compressed packages in current directory. Download the compressed package to a local device."));
        }
            break;
        default:
            break;
        }
    }
    break;
    // 解压失败
    case FI_Uncompress: {
        m_pFailurePage->setFailuerDes(tr("Extraction failed", "解压失败"));
        switch (eErrorInfo) {
        case EI_NoPlugin: {
            m_pFailurePage->setFailureDetail(tr("Plugin error"));
        }
        break;
        case EI_ArchiveDamaged: {
            m_pFailurePage->setFailureDetail(tr("The archive is damaged"));
        }
        break;
        case EI_ArchiveMissingVolume: {
            m_pFailurePage->setFailureDetail(tr("Some volumes are missing"));
        }
        break;
        case EI_WrongPassword: {
            m_pFailurePage->setFailureDetail(tr("Wrong password, please retry")); // 解压密码错误，请重试
        }
        break;
        case EI_LongFileName: {
            m_pFailurePage->setFailureDetail(tr("The file name is too long. Keep the name within 60 characters please."), m_strCurrentName); // 文件名过长
        }
        break;
        case EI_CreatFileFailed: {
            m_pFailurePage->setFailureDetail(tr("Failed to create \"%1\"").arg(UiTools::toShortString(m_fileWriteErrorName)));
        }
        break;
        case EI_ArchiveNoData: {
            m_pFailurePage->setFailureDetail(tr("No data in it"));
        }
        break;
        case EI_InsufficientDiskSpace: {
            m_pFailurePage->setFailureDetail(tr("Insufficient disk space"));
        }
        break;
        case EI_FileSeekError: {
            m_pFailurePage->setFailureDetail(tr("No extraction support in current directory. Download the compressed package to a local device."));
        }
            break;
        default:
            break;
        }
    }
    break;
    case FI_Convert: {
        m_pFailurePage->setFailuerDes(tr("Conversion failed"));
        switch (eErrorInfo) {
        case EI_LongFileName: {
            m_pFailurePage->setFailureDetail(tr("The file name is too long. Keep the name within 60 characters please."));
        }
        break;

        default:
            break;
        }
    }
    break;
    default:
        break;
    }

// 刷新错误界面显示
    m_ePageID = PI_Failure;
    refreshPage();
}

QSize MainWindow::getConfigWinSize()
{
    // 获取界面宽、高
    QVariant tempWidth = m_pSettings->value(MAINWINDOW_WIDTH_NAME);
    QVariant tempHeight = m_pSettings->value(MAINWINDOW_HEIGHT_NAME);
    int winWidth = MAINWINDOW_DEFAULTW;
    int winHeight = MAINWINDOW_DEFAULTH;

    // 设置界面宽度
    if (tempWidth.isValid()) {

        winWidth = tempWidth.toInt();
        winWidth = winWidth > MAINWINDOW_DEFAULTW ? winWidth : MAINWINDOW_DEFAULTW;
    }

    // 设置界面高度
    if (tempHeight.isValid()) {
        winHeight = tempHeight.toInt();
        winHeight = winHeight > MAINWINDOW_DEFAULTH ? winHeight : MAINWINDOW_DEFAULTH;
    }

    return QSize(winWidth, winHeight);
}

void MainWindow::saveConfigWinState()
{
    // 如果窗口是最大化状态，保存最大化标志和正常尺寸
    if (isMaximized()) {
        m_pSettings->setValue(MAINWINDOW_STATE_NAME, Qt::WindowMaximized);
        // 对于最大化窗口，我们需要保存正常尺寸而不是最大化尺寸
        // 使用默认尺寸或之前保存的正常尺寸
        QVariant tempWidth = m_pSettings->value(MAINWINDOW_WIDTH_NAME);
        QVariant tempHeight = m_pSettings->value(MAINWINDOW_HEIGHT_NAME);

        if (!tempWidth.isValid() || !tempHeight.isValid()) {
            // 如果没有之前保存的尺寸，使用默认尺寸
            m_pSettings->setValue(MAINWINDOW_WIDTH_NAME, MAINWINDOW_DEFAULTW);
            m_pSettings->setValue(MAINWINDOW_HEIGHT_NAME, MAINWINDOW_DEFAULTH);
        }
        // 如果有之前保存的尺寸，保持不变（不更新为最大化尺寸）
    } else {
        // 正常状态，保存当前尺寸和状态
        m_pSettings->setValue(MAINWINDOW_STATE_NAME, Qt::WindowNoState);
        // 保存窗口尺寸
        int w = width();
        int h = height();
        int winWidth = w > MAINWINDOW_DEFAULTW ? w : MAINWINDOW_DEFAULTW;
        int winHeight = h > MAINWINDOW_DEFAULTH ? h : MAINWINDOW_DEFAULTH;
        m_pSettings->setValue(MAINWINDOW_HEIGHT_NAME, winHeight);
        m_pSettings->setValue(MAINWINDOW_WIDTH_NAME, winWidth);
    }
    m_pSettings->sync();
}

void MainWindow::restoreConfigWinState()
{
    // 获取保存的窗口状态
    Qt::WindowState savedState = static_cast<Qt::WindowState>(
                m_pSettings->value(MAINWINDOW_STATE_NAME, Qt::WindowNoState).toInt());

    // 先设置正常尺寸
    resize(getConfigWinSize());

    // 然后应用状态
    if (savedState == Qt::WindowMaximized) {
        // 使用QTimer延迟执行，确保窗口完全初始化后再最大化
        QTimer::singleShot(0, this, [this]() {
            showMaximized();
        });
    }
}

void MainWindow::convertArchive(const QString &convertType)
{
    qCInfo(appLog) << "对压缩包进行格式转换" << convertType;
    m_operationtype = Operation_CONVERT;

    QString oldArchivePath = m_stUnCompressParameter.strFullPath; // 需要进行格式转换的压缩包的全路径
    QFileInfo oldArchive(oldArchivePath);

    QString newArchivePath = oldArchive.absolutePath() + QDir::separator() + oldArchive.completeBaseName() + "." + convertType; // 转换后压缩包的全路径，还未判断该文件名是否存在
    // 压缩后的文件名
    int num = 2;
    while (QFileInfo::exists(newArchivePath)) { // 如果文件名存在自动重命名 文件名+（2）...
        newArchivePath = oldArchive.absolutePath() + QDir::separator() + UiTools::handleFileName(m_pUnCompressPage->archiveFullPath())
                         + "(" + QString::number(num) + ")" + "." + convertType;
        num++;
    }

    m_strFinalConvertFile = newArchivePath;  // 记录格式转换后的文件名，在转换成功之后打开文件使用

    // 创建格式转换的job
    if (ArchiveManager::get_instance()->convertArchive(oldArchivePath, TEMPPATH + QDir::separator() + m_strProcessID + createTempPath(), newArchivePath)) {
        m_pProgressPage->setProgressType(PT_Convert);
        m_pProgressPage->setTotalSize(oldArchive.size() + DataManager::get_instance().archiveData().qSize);
        m_pProgressPage->setArchiveName(newArchivePath);
        m_pProgressPage->restartTimer();

        m_ePageID = PI_ConvertProgress;
        refreshPage();
    }
}

void MainWindow::updateArchiveComment()
{
    m_operationtype = Operation_Update_Comment;
    if (ArchiveManager::get_instance()->updateArchiveComment(m_stUnCompressParameter.strFullPath, m_comment)) {
        qCInfo(appLog) << "更新压缩包的注释信息";
    }
}

void MainWindow::addArchiveComment()
{
    m_operationtype = Operation_Add_Comment;
    if (!m_pCompressSettingPage->getComment().isEmpty()) {
        if (ArchiveManager::get_instance()->updateArchiveComment(m_stCompressParameter.strTargetPath + QDir::separator() + m_stCompressParameter.strArchiveName, m_pCompressSettingPage->getComment())) {
            m_operationtype = Operation_Add_Comment;
            m_ePageID = PI_CommentProgress;
            m_pProgressPage->setProgressType(PT_Comment);
            qCInfo(appLog) << "添加zip压缩包的注释信息";
        }
    }
}

void MainWindow::watcherArchiveFile(const QString &strFullPath)
{
    SAFE_DELETE_ELE(m_pFileWatcher);

    m_pFileWatcher = new DFileWatcher(strFullPath, this);
    m_pFileWatcher->startWatcher();

    connect(m_pFileWatcher, &DFileWatcher::fileMoved, this, [ = ]() { //监控压缩包，重命名时提示
        // 取消操作
        slotCancel();

        // 显示提示对话框
        TipDialog dialog(this);
        dialog.showDialog(tr("The archive was changed on the disk, please import it again."), tr("OK", "button"));

        resetMainwindow();
        m_ePageID = PI_Home;
        refreshPage();
    });

    connect(m_pFileWatcher, &DFileWatcher::fileDeleted, this, [ = ]() { //监控压缩包，重命名时提示
        QTimer::singleShot(1000, this, [=]()
        {
            if(QFile::exists(strFullPath)) {
                return;
            }
            // 取消操作
            if(m_stUpdateOptions.eType != UpdateOptions::Add) {
                slotCancel();
            }

            // 显示提示对话框
            TipDialog dialog(this);
            dialog.showDialog(tr("The archive was changed on the disk, please import it again."), tr("OK", "button"));

            resetMainwindow();
            m_ePageID = PI_Home;
            refreshPage();
        });
    });
}

QJsonObject MainWindow::creatShorcutJson()
{
    QJsonObject shortcut1;
    shortcut1.insert("name", tr("Close"));
    shortcut1.insert("value", "Alt+F4");

    QJsonObject shortcut2;
    shortcut2.insert("name", tr("Help"));
    shortcut2.insert("value", "F1");

    QJsonObject shortcut3;
    shortcut3.insert("name", tr("Select file"));
    shortcut3.insert("value", "Ctrl+O");

    QJsonObject shortcut4;
    shortcut4.insert("name", tr("Delete"));
    shortcut4.insert("value", "Delete");

    //    QJsonObject shortcut5;
    //    shortcut5.insert("name", tr("Rename"));
    //    shortcut5.insert("value", "F2");

    QJsonObject shortcut6;
    shortcut6.insert("name", tr("Display shortcuts"));
    shortcut6.insert("value", "Ctrl+Shift+?");

    QJsonArray shortcutArray;
    shortcutArray.append(shortcut1);
    shortcutArray.append(shortcut2);
    shortcutArray.append(shortcut3);
    shortcutArray.append(shortcut4);
    // shortcutArray.append(shortcut5);
    shortcutArray.append(shortcut6);

    QJsonObject shortcut_group;
    shortcut_group.insert("groupName", tr("Shortcuts"));
    shortcut_group.insert("groupItems", shortcutArray);

    QJsonArray shortcutArrayall;
    shortcutArrayall.append(shortcut_group);

    QJsonObject main_shortcut;
    main_shortcut.insert("shortcut", shortcutArrayall);

    return main_shortcut;
}

bool MainWindow::handleArguments_Open(const QStringList &listParam)
{
    if (listParam.count() == 0)
        return false;

    qCInfo(appLog) << "打开文件";
    m_eStartupType = StartupType::ST_Normal;
    // 加载单个压缩包数据
    loadArchive(listParam[0]);

    return true;
}

bool MainWindow::handleArguments_RightMenu(const QStringList &listParam)
{
    qCInfo(appLog) << "右键操作";

    QString strType = listParam.last();     // 获取最后一个参数
    // 获取所有文件名
    QStringList listFiles = listParam;
    listFiles.removeLast();

    if (listFiles.count() == 0) {
        return false;
    }

    if ("compress" == strType) {
        m_eStartupType = StartupType::ST_Compress;
        // 压缩
        m_pCompressPage->addCompressFiles(listFiles);
        m_pCompressSettingPage->setFileSize(listFiles, calSelectedTotalFileSize(listFiles));
        // 设置界面标识为压缩设置界面
        m_ePageID = PI_CompressSetting;
    } else if ("compress_to_7z" == strType || "compress_to_zip" == strType) {
        m_eStartupType = StartupType::ST_Compresstozip7z;

        // 压缩成指定格式
        QString strSuffix = ("compress_to_7z" == strType) ? ".7z" : ".zip";
        QFileInfo info = QFileInfo(listFiles[0]);
        QString strArchivePath = info.path();

        // 去除同名称文件
        listFiles = UiTools::removeSameFileName(listFiles);

        if (listFiles.count() == 1) {
            // 区分待压缩文件是否是文件夹，比如"1.7z"文件夹压缩，结果应该是"1.7z.7z"，不应该去掉后缀
            // 如果是普通文件，比如"1.txt"，应该使用完整的文件名再压缩，结果应该是"1.7z"
            if (info.isDir()) {
                strArchivePath += QDir::separator() + info.fileName().left(FILE_TRUNCATION_LENGTH) + strSuffix;
            } else {
                // 如果文件completeBaseName为空，使用完整的fileName作为压缩包名称,防止出现空名称的现象
                if (info.completeBaseName().isEmpty()) {
                    strArchivePath += QDir::separator() + info.fileName().left(FILE_TRUNCATION_LENGTH) + strSuffix;
                } else {
                    strArchivePath += QDir::separator() + info.completeBaseName().left(FILE_TRUNCATION_LENGTH) + strSuffix;
                }
            }

        } else {
            QString strpath = info.absolutePath();
            int iIndex = strpath.lastIndexOf(QDir::separator());
            //fixbug:163153 远程挂在目录下压缩多个文件，压缩文件夹存在路径中特殊字符
            //这里使用最后一个文件夹名进行压缩，防止特殊字符压缩不成功
            REG_EXP reg("^\s+|[\\:*\"'?<>|\r\n\t]");
            if (strpath.mid(iIndex).indexOf(reg) != -1) {
                QString folderName = strpath.split("=").last();
                // 处理长文件夹名称，避免超出系统限制
                if (folderName.length() + strSuffix.length() > FILE_TRUNCATION_LENGTH) {
                    folderName = folderName.left(FILE_TRUNCATION_LENGTH - strSuffix.length());
                }
                QString compressor = folderName + strSuffix;
                if (compressor.indexOf(reg) != -1)
                    compressor.remove(reg);
                strArchivePath += QDir::separator() + compressor;
            } else {
                QString folderName = strpath.mid(iIndex + 1); // 去掉前面的分隔符
                // 处理长文件夹名称，避免超出系统限制
                if (folderName.length() + strSuffix.length() > FILE_TRUNCATION_LENGTH) {
                    folderName = folderName.left(FILE_TRUNCATION_LENGTH - strSuffix.length());
                }
                strArchivePath += QDir::separator() + folderName + strSuffix;
            }
        }

        // 检查源文件中是否包含即将生成的压缩包
        if (listFiles.contains(strArchivePath)) {
            showWarningDialog(tr("The name is the same as that of the compressed archive, please use another one"));
            return false;
        }

        // 判断本地是否存在此压缩包
        QFileInfo archiveInfo(strArchivePath);
        if (archiveInfo.exists()) {
            OverwriteQueryDialog dialog(this);
            dialog.setShowApplyAll(false);
            dialog.showDialog(archiveInfo.fileName());
            if (OR_Overwrite == dialog.getDialogResult()) {
                QFile::remove(archiveInfo.filePath());
            } else {
                return false;
            }
        }

        QStringList listCompressFiles = listFiles;
//        listCompressFiles.removeLast();   // 获取所有压缩包全路径

        // 创建压缩所需相关数据，调用压缩参数
        QList<FileEntry> listEntry;
        QString strDestination = strArchivePath;
        CompressOptions options;

        // 构建压缩文件数据
        foreach (QString strFile, listCompressFiles) {
            FileEntry stFileEntry;
            stFileEntry.strFullPath = strFile;
            listEntry.push_back(stFileEntry);
        }

        m_operationtype = Operation_Create;
        m_ePageID = PI_CompressProgress;

        m_stCompressParameter.listCompressFiles = listCompressFiles;
        m_stCompressParameter.strTargetPath = archiveInfo.filePath();
        m_stCompressParameter.strArchiveName = archiveInfo.fileName();
        m_pProgressPage->setProgressType(PT_Compress);
        m_pProgressPage->setArchiveName(m_stCompressParameter.strArchiveName);
        m_pProgressPage->setPushButtonCheckable(false, false);

        // 计算大小
        if (nullptr != m_mywork) {
            m_mywork->deleteLater();
            m_mywork = nullptr;
        }
        m_mywork = new CalculateSizeThread(listFiles, strArchivePath, listEntry, options/*, this*/);
        connect(m_mywork, &CalculateSizeThread::signalFinishCalculateSize, this, &MainWindow::slotFinishCalculateSize);
        connect(m_mywork, &CalculateSizeThread::signalError, this, &MainWindow::slotCheckFinished);
        m_mywork->start();

    } else if ("batch_compress_to_7z" == strType || "batch_compress_to_zip" == strType) {
        m_eStartupType = StartupType::ST_Compresstozip7z;
        const QString strSuffix = ("batch_compress_to_7z" == strType) ? ".7z" : ".zip";

        listFiles = uniqueFilesByAbsolutePath(listFiles);
        if (listFiles.isEmpty()) {
            return false;
        }

        // 记录源文件所在目录不可写的项，后续按跳过/失败处理，不整批中止
        QStringList listNoPermFiles;
        QStringList listNoPermReasons;
        QStringList listPermittedFiles;
        for (const QString &strFile : listFiles) {
            if (checkHerePath(QFileInfo(strFile).path())) {
                listPermittedFiles << strFile;
            } else {
                listNoPermFiles << strFile;
                listNoPermReasons << tr("You do not have permission to save files here, please change and retry");
            }
        }
        listFiles = listPermittedFiles;

        // 右键批量压缩：各文件在其所在目录生成压缩包，strTargetDir 传空表示用各文件所在目录
        QStringList listTargetPaths = generateBatchTargetPaths(listFiles, strSuffix, QString());
        QList<FileEntry> listBatchEntry;
        for (const QString &strFile : listFiles) {
            FileEntry entry;
            entry.strFullPath = strFile;
            entry.strFileName = QFileInfo(strFile).fileName();
            entry.isDirectory = QFileInfo(strFile).isDir();
            listBatchEntry << entry;
        }
        if (listFiles.isEmpty()) {
            if (!listNoPermFiles.isEmpty()) {
                showBatchFailurePage(0, listNoPermFiles, listNoPermReasons);
                return true;
            }
            return false;
        }
        BatchConflictResult conflictResult;
        if (!resolveBatchTargetConflicts(listFiles, listTargetPaths, &listBatchEntry,
                                         false, &conflictResult)) {
            return false;
        }
        conflictResult.listSkippedItems = listNoPermFiles + conflictResult.listSkippedItems;
        conflictResult.listSkippedReasons = listNoPermReasons + conflictResult.listSkippedReasons;
        if (listFiles.isEmpty()) {
            if (!conflictResult.listSkippedItems.isEmpty()) {
                showBatchFailurePage(0, conflictResult.listSkippedItems,
                                     conflictResult.listSkippedReasons);
                return true;
            }
            return false;
        }

        m_operationtype = Operation_Create;
        m_pProgressPage->setProgressType(PT_Compress);
        m_pProgressPage->setTotalSize(0);
        m_pProgressPage->setArchiveName(tr("Batch compress"));
        m_pProgressPage->restartTimer();
        m_pProgressPage->setPushButtonCheckable(false, false);
        m_ePageID = PI_CompressProgress;
        refreshPage();

        CompressOptions options;
        // 与右键单文件快捷压缩保持一致，避免不同插件回退到各自的默认压缩等级
        options.iCompressionLevel = 1;

        m_iBatchSuccessCount = 0;
        m_iBatchFailedCount = 0;
        m_listBatchFailedItems.clear();
        m_listBatchFailedReasons.clear();
        m_listBatchSuccessPaths.clear();

        m_stBatchCreateParam.listFiles = listFiles;
        m_stBatchCreateParam.listTargetPaths = listTargetPaths;
        m_stBatchCreateParam.listEntries = listBatchEntry;
        m_stBatchCreateParam.listSkippedItems = conflictResult.listSkippedItems;
        m_stBatchCreateParam.listSkippedReasons = conflictResult.listSkippedReasons;
        m_stBatchCreateParam.listOverwriteTargets = conflictResult.listOverwriteTargets;
        m_stBatchCreateParam.options = options;
        m_stBatchCreateParam.strSuffix = strSuffix;
        m_stBatchCreateParam.strMimeType = (".7z" == strSuffix)
                ? QStringLiteral("application/x-7z-compressed")
                : QStringLiteral("application/zip");

        if (nullptr != m_mywork) {
            m_mywork->deleteLater();
            m_mywork = nullptr;
        }
        m_mywork = new CalculateSizeThread(listFiles, QString(), listBatchEntry, options, this);
        m_mywork->setBatchMode(true);
        connect(m_mywork, &CalculateSizeThread::signalFinishCalculateSize,
                this, &MainWindow::slotBatchFinishCalculateSize);
        m_mywork->start();

    } else if ("extract" == strType) {
        m_eStartupType = StartupType::ST_Extract;

        if (listFiles.count() == 1) {
            // 单个压缩包，打开
            loadArchive(listFiles[0]);
        } else {
            // 多个压缩包，显示文件选择对话框，选择解压路径
            QFileInfo fileInfo(listFiles[0]);
            QString strDefaultPath;
            // 根据设置选项设置默认解压路径
            if ("" != m_pSettingDlg->getDefaultExtractPath()) {
                strDefaultPath = m_pSettingDlg->getDefaultExtractPath();
            } else {
                strDefaultPath = fileInfo.path();
            }
            // 弹出文件选择对话框，选择解压路径
            DFileDialog dialog(this);
            dialog.setAcceptMode(DFileDialog::AcceptOpen);
            dialog.setFileMode(DFileDialog::Directory);
            dialog.setWindowTitle(tr("Find directory"));
            dialog.setDirectory(strDefaultPath);
            // 处理操作
            int mode = dialog.exec();

            if (mode != QDialog::Accepted) { // 没有选择解压路径
                delayQuitApp();
                return false;
            }

            // 获取解压路径
            QList< QUrl > listSelectpath = dialog.selectedUrls();
            QString strExtractPath = listSelectpath.at(0).toLocalFile();

            // 构建批量解压参数
            m_stUnCompressParameter.bBatch = true;
            m_stUnCompressParameter.listBatchFiles = listFiles;
            m_stUnCompressParameter.strExtractPath = strExtractPath;

            m_operationtype = Operation_Extract;
            // 调用批量解压
            if (ArchiveManager::get_instance()->batchExtractFiles(listFiles, strExtractPath/*, m_pSettingDlg->isAutoCreatDir()*/)) {
                qint64 qSize = 0;
                foreach (QString strFile, listFiles) {
                    qSize += QFile(strFile).size();
                }
                // 设置进度界面参数
                m_pProgressPage->setProgressType(PT_UnCompress);
                m_pProgressPage->setTotalSize(qSize);
                m_pProgressPage->setArchiveName(listFiles[0]);
                m_pProgressPage->restartTimer(); // 重启计时器
                m_ePageID = PI_UnCompressProgress;
            } else {
                // 无可用插件
                showErrorMessage(FI_Uncompress, EI_NoPlugin);
            }
        }
    } else if ("extract_here" == strType) {
        m_eStartupType = StartupType::ST_ExtractHere;               // 启动类型
        // 解压到当前文件夹
        rightExtract2Path(m_eStartupType, listFiles/*, QFileInfo(listFiles[0]).path()*/);
    } else if ("extract_to_specifypath" == strType) {
        m_eStartupType = StartupType::ST_Extractto;
        // 解压到xx文件夹（倒数第二个参数为解压路径）
        QString strPath = listFiles.last();     // 获取解压全路径
        QStringList listArchives = listFiles;
//        listArchives.removeLast();   // 获取所有压缩包全路径
        // 解压到指定路径
        rightExtract2Path(m_eStartupType, listArchives/*, strPath*/);
    }

    return true;
}

bool MainWindow::handleArguments_Append(const QStringList &listParam)
{
    if (listParam.size() < 3) {
        delayQuitApp();
        return false;
    }

    QString archiveName = listParam.first();
    //处理分卷包名称
    QString transFile = archiveName;
    UiTools::transSplitFileName(transFile, m_stUnCompressParameter.eSplitVolume);

    // 监听压缩包
    watcherArchiveFile(transFile);

    QStringList listFiles;
    for (int i = 1; i < listParam.size() - 1; ++i) {
        listFiles.push_back(listParam.at(i));
    }

    // 去除同名称文件
    listFiles = UiTools::removeSameFileName(listFiles);

    // 如果追加文件包含了压缩包本身，给出提示语
    if (listFiles.contains(transFile)) {
        showWarningDialog(tr("You cannot add the archive to itself"));
        return false;
    }

    QStringList listSupportedMimeTypes = PluginManager::get_instance().supportedWriteMimeTypes(PluginManager::SortByComment);     // 获取支持的压缩格式
    CustomMimeType mimeType = determineMimeType(transFile);
    // 构建压缩包加载之后的数据
    m_stUnCompressParameter.strFullPath = archiveName;
    QFileInfo fileinfo(transFile);
    m_stUnCompressParameter.bCommentModifiable = (mimeType.name() == "application/zip") ? true : false;
    m_stUnCompressParameter.bMultiplePassword = false;
    m_stUnCompressParameter.bModifiable = (listSupportedMimeTypes.contains(mimeType.name()) && fileinfo.isWritable()
                                           && m_stUnCompressParameter.eSplitVolume == UnCompressParameter::ST_No); // 支持压缩且文件可写的非分卷格式才能修改数据
    if (!m_stUnCompressParameter.bModifiable) { // 不支持修改数据的压缩包进行提示
        TipDialog dialog(this);
        dialog.showDialog(tr("You cannot add files to archives in this file type"), tr("OK", "button"), DDialog::ButtonNormal);
        delayQuitApp();
        return false;
    }

    qCInfo(appLog) << "向压缩包中添加文件";
    m_eStartupType = StartupType::ST_DragDropAdd;

    CompressOptions options;
    QList<FileEntry> listEntry;

    options.qTotalSize = fileinfo.size(); // 拖拽追加由于没有list，不能获取压缩包原文件总大小，libarchive使用压缩包大小代替计算进度
    // 构建压缩文件数据
    foreach (QString strFile, listFiles) {
        FileEntry stFileEntry;
        stFileEntry.strFullPath = strFile;
        if (!QFileInfo(strFile).isDir()) {
            stFileEntry.qSize = QFileInfo(strFile).size(); // 原文件大小，供libarchive追加进度使用
        } else {
            stFileEntry.isDirectory = true;
        }

        listEntry.push_back(stFileEntry);
    }

    // 切换进度界面
    m_pProgressPage->setProgressType(PT_CompressAdd);
    m_pProgressPage->setArchiveName(archiveName);
    m_operationtype = Operation_Add;
    m_ePageID = PI_AddCompressProgress;
    m_pProgressPage->setPushButtonCheckable(false, false);

    // 计算大小
    if (nullptr != m_mywork) {
        m_mywork->deleteLater();
        m_mywork = nullptr;
    }
    m_mywork = new CalculateSizeThread(listFiles, transFile, listEntry, options/*, this*/);
    connect(m_mywork, &CalculateSizeThread::signalFinishCalculateSize, this, &MainWindow::slotFinishCalculateSize);
    connect(m_mywork, &CalculateSizeThread::signalError, this, &MainWindow::slotCheckFinished);
    m_mywork->start();

    return true;
}
#include <QSet>
void MainWindow::rightExtract2Path(StartupType eType, const QStringList &listFiles/*, const QString &strTargetPath*/)
{
    if (listFiles.count() == 0) {
        return;
    }

    QString strExtractPath;
    if (StartupType::ST_ExtractHere == m_eStartupType) {
        // 解压到当前文件夹时获取当前文件夹路径
        strExtractPath = QFileInfo(listFiles[0]).path();
    } else {
        // 解压到指定路径时根据压缩包数量判断
        if (listFiles.count() == 1) {
            strExtractPath = QFileInfo(listFiles[0]).path() + QDir::separator() + UiTools::handleFileName(listFiles[0]);
        } else {
            QFileInfo info(listFiles[0]);
            QString strpath = info.absolutePath();
            strExtractPath = info.path();
            int iIndex = strpath.lastIndexOf(QDir::separator());
            strExtractPath += QDir::separator() + strpath.mid(iIndex);
        }
    }

    // 对压缩包文件名进行处理
    QStringList listTransFiles;
    QMap<QString, UnCompressParameter::SplitType> mapType;
    for (int i = 0; i < listFiles.count(); ++i) {
        QString strFileName = listFiles[i];
        UnCompressParameter::SplitType eSplitVolume = UnCompressParameter::SplitType::ST_No;
        UiTools::transSplitFileName(strFileName, eSplitVolume);
        listTransFiles << strFileName;
        mapType[strFileName] = eSplitVolume;
    }
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    listTransFiles = listTransFiles.toSet().toList();   // 处理重复文件，防止出现重复的分卷文件名
#else
    // 使用 QSet 去除重复的文件名，然后再转换回 QStringList
    QSet<QString> setTransFiles(listTransFiles.begin(), listTransFiles.end());
    listTransFiles = QStringList(setTransFiles.begin(), setTransFiles.end());
#endif

    if (listTransFiles.count() == 1) {
        // 单个压缩包解压
        m_stUnCompressParameter.eSplitVolume = mapType[listTransFiles[0]];
        // 单个压缩包，解压到当前文件夹
        QFileInfo fileinfo(listTransFiles[0]);
        if (fileinfo.exists()) {
            ExtractionOptions options;
            // 构建解压参数
            options.strTargetPath = strExtractPath;
            options.bExistList = false;
            options.bAllExtract = true;
            options.qComressSize = fileinfo.size();
            options.qSize = fileinfo.size(); // 解压到当前文件夹由于没有list，不能获取压缩包原文件总大小，libarchive使用压缩包大小代替计算进度

            // 如果是者右键解压缩，根据设置选项判断是否自动创建文件夹，给出解压路径
            // 如果是右键解压到当前文件夹，则不创建文件夹（bug 162597）
            if (ST_Extract == eType) {
                QString strAutoPath = getExtractPath(fileinfo.fileName());
                // 根据是否自动创建文件夹处理解压路径
                if (!strAutoPath.isEmpty()) {
                    options.strTargetPath += QDir::separator() + strAutoPath;
                }
            }

            m_stUnCompressParameter.strExtractPath = options.strTargetPath; // 解压路径
            m_stUnCompressParameter.strFullPath = listTransFiles[0];     // 压缩包全路径

            m_operationtype = Operation_Extract;

            // zip分卷指定使用cli7zplugin
            UiTools::AssignPluginType eType = (UnCompressParameter::ST_Zip == m_stUnCompressParameter.eSplitVolume) ?
                                              (UiTools::AssignPluginType::APT_Cli7z) : (UiTools::AssignPluginType::APT_Auto);

            // tar.7z特殊处理，右键解压缩到当前文件夹使用cli7zplugin
            if (listTransFiles[0].endsWith(QLatin1String(".tar.7z"))
                    && determineMimeType(listTransFiles[0]).name() == QLatin1String("application/x-7z-compressed")) {
                options.bTar_7z = true;
                eType = UiTools::AssignPluginType::APT_Cli7z;
            }

            // 调用解压函数-----------------------------------7z非001卷解压到当前文件夹需要使用处理后的文件名
            if (ArchiveManager::get_instance()->extractFiles(listTransFiles[0], QList<FileEntry>(), options, eType)) {
                // 设置进度界面参数
                m_pProgressPage->setProgressType(PT_UnCompress);
                m_pProgressPage->setTotalSize(options.qComressSize);
                m_pProgressPage->setArchiveName(listTransFiles[0]);
                m_pProgressPage->restartTimer(); // 重启计时器
                m_ePageID = PI_UnCompressProgress;
            }
        } else {
            // 可能分卷文件缺失，所以解压到当前文件夹失败
            m_ePageID = PI_Failure;
            showErrorMessage(FI_Uncompress, EI_ArchiveMissingVolume);
        }
    } else {
        // 批量解压（无论有没有设置自动创建文件夹，内部解压时都需要自动创建文件夹）
        // 多个压缩包解压到当前文件夹
        // 构建批量解压参数
        m_stUnCompressParameter.bBatch = true;
        m_stUnCompressParameter.listBatchFiles = listTransFiles;
        m_stUnCompressParameter.strExtractPath = strExtractPath;

        m_operationtype = Operation_Extract;
        if (ArchiveManager::get_instance()->batchExtractFiles(listTransFiles, m_stUnCompressParameter.strExtractPath/*, m_pSettingDlg->isAutoCreatDir()*/)) {
            qint64 qSize = 0;
            foreach (QString strFile, listTransFiles) {
                qSize += QFile(strFile).size();
            }
            // 设置进度界面参数
            m_pProgressPage->setProgressType(PT_UnCompress);
            m_pProgressPage->setTotalSize(qSize);
            m_pProgressPage->setArchiveName(listTransFiles[0]);
            m_pProgressPage->restartTimer(); // 重启计时器
            m_ePageID = PI_UnCompressProgress;
        } else {
            // 无可用插件
            showErrorMessage(FI_Uncompress, EI_NoPlugin);
        }
    }
}

int MainWindow::showWarningDialog(const QString &msg, const QString &strToolTip)
{
    // 使用封装好的提示对话框
    TipDialog dialog(this);
    return dialog.showDialog(msg, tr("OK", "button"), DDialog::ButtonNormal, strToolTip);
}

void MainWindow::moveDialogToCenter(DDialog *dialog)
{
    QRect screenRect =  QGuiApplication::primaryScreen()->availableGeometry();
    dialog->move(screenRect.x() + ((screenRect.width() / 2) - (dialog->width() / 2)), screenRect.y() + ((screenRect.height() / 2) - (dialog->height() / 2)));
}

void MainWindow::delayQuitApp()
{
    QTimer::singleShot(100, this, [ = ] { // 发信号退出应用
        emit sigquitApp();
    });
}

bool MainWindow::getCurrentStatus()
{
    return ArchiveManager::get_instance()->currentStatus();
}

void MainWindow::slotExtract2Path(const QList<FileEntry> &listSelEntry, const ExtractionOptions &stOptions)
{
    qCInfo(appLog) << "提取文件至:" << stOptions.strTargetPath;
    m_stUnCompressParameter.strExtractPath = stOptions.strTargetPath;     // 存储提取路径
    m_operationtype = Operation_SingleExtract; //提取操作
    QString strArchiveFullPath = m_pUnCompressPage->archiveFullPath();

    // 存储提取之后的文件
    m_stUnCompressParameter.listExractFiles.clear();
    for (int i = 0; i < listSelEntry.count(); ++i) {
        QString strFullPath = listSelEntry[i].strFullPath;
        m_stUnCompressParameter.listExractFiles << stOptions.strTargetPath + QDir::separator() + strFullPath.remove(0, stOptions.strDestination.size());
    }

    // 提取删除操作使用小弹窗进度
    m_pProgressdialog->clearprocess();
    m_pProgressdialog->setCurrentTask(strArchiveFullPath);

    if (!ArchiveManager::get_instance()->extractFiles2Path(strArchiveFullPath, listSelEntry, stOptions)) {
        // 无可用插件
        showErrorMessage(FI_Uncompress, EI_NoPlugin);
    } else {
        m_pProgressdialog->showDialog();
        m_pProgressdialog->setProcess(1);
    }
}

void MainWindow::slotDelFiles(const QList<FileEntry> &listSelEntry, qint64 qTotalSize)
{
    qCInfo(appLog) << "删除文件:";
    m_operationtype = Operation_DELETE; //提取操作
    QString strArchiveFullPath = m_pUnCompressPage->archiveFullPath();
    if (ArchiveManager::get_instance()->deleteFiles(strArchiveFullPath, listSelEntry)) {
        // 设置更新选项
        m_stUpdateOptions.reset();
        m_stUpdateOptions.eType = UpdateOptions::Delete;
        m_stUpdateOptions.listEntry << listSelEntry;
        m_stUpdateOptions.qSize = qTotalSize;

        // 设置进度界面参数
        m_pProgressPage->setProgressType(PT_Delete);
        m_pProgressPage->setTotalSize(qTotalSize);
        m_pProgressPage->setArchiveName(strArchiveFullPath);
        m_pProgressPage->restartTimer(); // 重启计时器
        m_ePageID = PI_DeleteProgress;
        refreshPage();
    } else {
        // 无可用插件
        showErrorMessage(FI_Delete, EI_NoPlugin);
    }
}

void MainWindow::slotRenameFile(const FileEntry &SelEntry, qint64 qTotalSize)
{
    // 调用添加文件接口
    CompressOptions options;
    options.strDestination = m_pUnCompressPage->getCurPath();   // 获取追加目录
    options.strPassword = ArchiveManager::get_instance()->getCurFilePassword();
    ArchiveData &stArchiveData = DataManager::get_instance().archiveData();
    options.qTotalSize = stArchiveData.qSize; // 原压缩包内文件总大小，供libarchive追加进度使用
    QList<FileEntry> sListEntry;
    sListEntry << SelEntry;
    //判断是否重名，重名不做操作
    QString strAlias;
    if (!SelEntry.strFullPath.endsWith(QDir::separator())) { //文件重命名
        QString strPath = QFileInfo(SelEntry.strFullPath).path();
        if(strPath == "." || strPath.isEmpty() || strPath.isNull()) {
            strAlias = SelEntry.strAlias;
        } else {
            strAlias = strPath + QDir::separator() + SelEntry.strAlias;
        }
    } else { //文件夹重命名
        QString strPath = QFileInfo(SelEntry.strFullPath.left(SelEntry.strFullPath.length() - 1)).path();
        if(strPath == "."){
            strAlias = SelEntry.strAlias + QDir::separator();
        } else {
            strAlias = strPath + QDir::separator() + SelEntry.strAlias + QDir::separator();
        }
    }
    if(stArchiveData.mapFileEntry.keys().contains(strAlias)) {//判断是否重名，重名不做操作
        qCInfo(appLog) << "The name already exists! " << strAlias;
        emit sigRenameFile();
        return;
    }
    QString strArchiveFullPath = m_pUnCompressPage->archiveFullPath();
    if (ArchiveManager::get_instance()->renameFiles(strArchiveFullPath, sListEntry)) {
        // 设置更新选项
        m_stUpdateOptions.reset();
        m_stUpdateOptions.eType = UpdateOptions::Rename;
        m_stUpdateOptions.listEntry << SelEntry;
        m_stUpdateOptions.qSize = qTotalSize;

        // 设置进度界面参数
        m_pProgressPage->setProgressType(PT_Rename);
        m_pProgressPage->setTotalSize(qTotalSize);
        m_pProgressPage->setArchiveName(strArchiveFullPath);
        m_pProgressPage->restartTimer(); // 重启计时器
        m_ePageID = PI_RenameProgress;
        refreshPage();
    } else {
        // 无可用插件
        showErrorMessage(FI_Rename, EI_NoPlugin);
    }
}

void MainWindow::slotReceiveCurArchiveName(const QString &strArchiveName)
{
    m_pProgressPage->setArchiveName(strArchiveName);
}

void MainWindow::slotOpenFile(const FileEntry &entry, const QString &strProgram)
{
    m_operationtype = Operation_TempExtract_Open;
    // 设置解压临时路径
    QString strArchiveFullPath = m_pUnCompressPage->archiveFullPath();
    QString strTempExtractPath = TEMPPATH + QDir::separator() + m_strProcessID + createTempPath();  // 拼接临时路径
    QString strOpenFile =  strTempExtractPath + QDir::separator() + entry.strFileName;     // 临时解压文件全路径
    m_pOpenFileWatcher->setCurOpenFile(strOpenFile);
    if (ArchiveManager::get_instance()->openFile(strArchiveFullPath, entry, strTempExtractPath, strProgram)) {
        // 进入打开加载界面
        m_pLoadingPage->setDes(tr("Loading, please wait..."));
        m_pLoadingPage->startLoading();     // 开始加载
        m_ePageID = PI_Loading;
        refreshPage();
    } else {
        // 无可用插件
        showErrorMessage(FI_Uncompress, EI_NoPlugin);
    }
}

void MainWindow::slotOpenFileChanged(const QString &strPath)
{
    QMap<QString, bool> &mapStatus = m_pOpenFileWatcher->getFileHasModified();
    QMap<QString, QString> mapPassword = m_pOpenFileWatcher->getFilePassword();
    qCInfo(appLog) << strPath;
    if(property(ORDER_JSON).isValid()) {
        if(m_pUnCompressPage) {
            QVariantMap mapdata = m_pUnCompressPage->mapOrderJson();
            if(mapdata.contains(ORDER_EDIT)) {
                if(!mapdata.value(ORDER_EDIT).toBool()) return;
            }
        }
    }
    if ((mapStatus.find(strPath) != mapStatus.end()) && (!mapStatus[strPath])) {

        mapStatus[strPath] = true;
        QFileInfo file(strPath);
        QString strDesText = QObject::tr("%1 changed. Do you want to save changes to the archive?").arg(UiTools::toShortString(file.fileName()));

        SimpleQueryDialog dialog(this);
        int iResult = dialog.showDialog(strDesText, tr("Cancel", "button"), DDialog::ButtonNormal, tr("Update", "button"), DDialog::ButtonRecommend);
        if (1 == iResult) {
            // 对重命名或删除导致的文件不存在的情况，不给出任何提示，且从文件监控中去掉此文件
            if (!QFile::exists(strPath)) {
                mapStatus.remove(strPath);
                mapPassword.remove(strPath);
                return;
            }

            if (!m_stUnCompressParameter.bModifiable) { // 不支持修改文件的压缩包
                ConvertDialog dialogConvert(this); // 询问是否进行格式转换
                QStringList ret = dialogConvert.showDialog();

                if (ret.at(0) == "true") { // 进行格式转换
                    convertArchive(ret.at(1));
                }

                return;
            }

            // 更新压缩包数据
            addFiles2Archive(QStringList() << strPath, mapPassword[strPath]);
        }

        mapStatus[strPath] = false;

        // 这里需要再次添加文件监控，因为某些应用修改文件是先删除再创建，所以需要再次监听
        m_pOpenFileWatcher->addWatchFile(strPath);
    }
}

void MainWindow::slotPause()
{
    ArchiveManager::get_instance()->pauseOperation();
}

void MainWindow::slotContinue()
{
    ArchiveManager::get_instance()->continueOperation();
}

void MainWindow::slotCancel()
{
    ArchiveManager::get_instance()->cancelOperation();
}

void MainWindow::slotAddFiles(const QStringList &listFiles, const QString &strPassword)
{
    // 向压缩包中添加文件
    addFiles2Archive(listFiles, strPassword);
}

void MainWindow::slotSuccessView()
{
    if (m_pSuccessPage->getSuccessType() == SI_Convert) { // 格式转换点击查看文件重新加载转换后的压缩文件
        loadArchive(m_strFinalConvertFile);
    } else {
        // 若文件服务线程不为空，查看相应的文件
        if (m_pDDesktopServicesThread && m_pDDesktopServicesThread->hasFiles())
            m_pDDesktopServicesThread->start();
    }
}

void MainWindow::slotSuccessReturn()
{
    switch (m_pSuccessPage->getSuccessType()) {
    // 压缩成功
    case SI_Compress: {
        m_pCompressPage->clear();   // 清空压缩界面
    }
    break;
    // 解压成功
    case SI_UnCompress: {
        m_pUnCompressPage->clear(); // 清空解压界面
    }
    break;
    // 转换成功
    case SI_Convert: {
        m_pUnCompressPage->clear(); // 清空解压界面
    }
    break;
//    default:
//        break;
    }

    resetMainwindow();
    m_ePageID = PI_Home;
    refreshPage();
}

void MainWindow::slotFailureRetry()
{
    switch (m_pFailurePage->getFailureInfo()) {
    case FI_Compress: {
        m_ePageID = PI_CompressSetting;  // 返回到列表设置界面
    }
    break;
    case FI_Load: {
        // Retry opening the same archive (e.g. wrong password).
        const QString archivePath = m_stUnCompressParameter.strFullPath;
        if (!archivePath.isEmpty()) {
            loadArchive(archivePath);
        } else {
            m_ePageID = PI_Home;
            refreshPage();
        }
        return;
    }
    break;
    case FI_Uncompress: {
        if (StartupType::ST_ExtractHere == m_eStartupType || StartupType::ST_Extractto == m_eStartupType) {
            // 右键解压到当前文件夹
        } else {
            // 普通加载解压
            m_ePageID = PI_UnCompress;  // 返回到列表界面
        }
    }
    break;
    case FI_Convert: {
        m_ePageID = PI_UnCompress;  // 返回到列表界面
    }
    break;
    default:
        break;
    }

    refreshPage();
}

void MainWindow::slotFailureReturn()
{
    switch (m_pFailurePage->getFailureInfo()) {
    case FI_Compress: {
        m_pCompressPage->clear();   // 清空压缩界面
    }
    break;
    case FI_Uncompress: {
        m_pUnCompressPage->clear(); // 清空解压界面
    }
    break;
    case FI_Convert: {
        m_pUnCompressPage->clear(); // 清空解压界面
    }
    break;
    default:
        break;
    }

    resetMainwindow();
    m_ePageID = PI_Home;
    refreshPage();
}

void MainWindow::slotTitleCommentButtonPressed()
{
    //    qCInfo(appLog) << __FUNCTION__;
    // 文件名
    QFileInfo file(m_stUnCompressParameter.strFullPath);

    if (m_isFirstViewComment) {
        // 记录修改前压缩包本身的注释
        m_comment = DataManager::get_instance().archiveData().strComment;
    }

    if (PI_UnCompress == m_ePageID) {
        DDialog *dialog = new DDialog(this);
        dialog->setWindowTitle(tr("File info"));
        dialog->setFixedWidth(300);
        DFontSizeManager::instance()->bind(dialog, DFontSizeManager::T6, QFont::Medium);

        // 整体布局
        QVBoxLayout *mainLayout = new QVBoxLayout;

        // 控件标题的字体
        QFont titleFont;
        titleFont.setWeight(QFont::Medium);

        // 压缩包具体信息内容的字体
        QFont infoFont;
        infoFont.setPixelSize(12);
        infoFont.setWeight(QFont::Normal);

        QList<DArrowLineDrawer *> expandGroup;

        // 基本信息控件的布局
        QVBoxLayout *basicInfoLayout = new QVBoxLayout;

        // 基本信息控件
        DArrowLineDrawer *basicInfoDrawer = new DArrowLineDrawer;
        basicInfoDrawer->setFont(titleFont);
        basicInfoDrawer->setTitle(tr("Basic info"));
        basicInfoDrawer->setFixedHeight(30);
        basicInfoDrawer->setExpand(true);
        basicInfoDrawer->setSeparatorVisible(false);  // 无效！
        basicInfoDrawer->setExpandedSeparatorVisible(false);
        expandGroup.append(basicInfoDrawer);

        // 基本信息Frame
        DFrame *basicInforFrame = new DFrame;

        // 基本信息具体内容布局
        QFormLayout *basicInfoFormLayout = new QFormLayout;
        basicInfoFormLayout->setHorizontalSpacing(35);
        basicInfoFormLayout->setVerticalSpacing(7);
        basicInfoFormLayout->setLabelAlignment(Qt::AlignLeft);

        DLabel *left1 = new DLabel(tr("Size"));
        DLabel *left2 = new DLabel(tr("Type"));
        DLabel *left3 = new DLabel(tr("Location"));
        DLabel *left4 = new DLabel(tr("Time created"));
        DLabel *left5 = new DLabel(tr("Time accessed"));
        DLabel *left6 = new DLabel(tr("Time modified"));

        left1->setFont(infoFont);
        left2->setFont(infoFont);
        left3->setFont(infoFont);
        left4->setFont(infoFont);
        left5->setFont(infoFont);
        left6->setFont(infoFont);

        DLabel *right1 = new DLabel(UiTools::humanReadableSize(file.size(), 1));
        DLabel *right2 = new DLabel(tr("Archive"));
        DLabel *right3 = new DLabel(file.filePath());
        QString str2 = fontMetrics().elidedText(file.filePath(), Qt::ElideMiddle, 150);
        right3->setText(str2);
        right3->setToolTip(file.filePath());
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        DLabel *right4 = new DLabel(file.created().toString("yyyy/MM/dd hh:mm:ss"));
#else
        DLabel *right4 = new DLabel(file.birthTime().toString("yyyy/MM/dd hh:mm:ss"));
#endif
        DLabel *right5 = new DLabel(file.lastRead().toString("yyyy/MM/dd hh:mm:ss"));
        DLabel *right6 = new DLabel(file.lastModified().toString("yyyy/MM/dd hh:mm:ss"));

        right1->setFont(infoFont);
        right2->setFont(infoFont);
        right3->setFont(infoFont);
        right4->setFont(infoFont);
        right5->setFont(infoFont);
        right6->setFont(infoFont);

        basicInfoFormLayout->addRow(left1, right1);
        basicInfoFormLayout->addRow(left2, right2);
        basicInfoFormLayout->addRow(left3, right3);
        basicInfoFormLayout->addRow(left4, right4);
        basicInfoFormLayout->addRow(left5, right5);
        basicInfoFormLayout->addRow(left6, right6);

        basicInforFrame->setLayout(basicInfoFormLayout);
        basicInfoDrawer->setContent(basicInforFrame);
        basicInfoLayout->setContentsMargins(0, 0, 0, 0);
        basicInfoLayout->addWidget(basicInfoDrawer, Qt::AlignTop);

        // 注释的控件
        DArrowLineDrawer *commentDrawer = new DArrowLineDrawer;
        commentDrawer->setFont(titleFont);
        commentDrawer->setTitle(tr("Comment"));
        commentDrawer->setFixedHeight(30);
        commentDrawer->setExpand(true);
        commentDrawer->setSeparatorVisible(false);  // 无效！
        commentDrawer->setExpandedSeparatorVisible(false);
        expandGroup.append(commentDrawer);

        // 注释Frame布局
        DFrame *commentFrame = new DFrame;

        // 显示注释内容的布局
        QVBoxLayout *texteditLayout = new QVBoxLayout;

        // 显示注释内容的控件
        DTextEdit *commentTextedit = new DTextEdit(commentDrawer);
        commentTextedit->setTabChangesFocus(true); //使用tab按键切换焦点功能
        bool isReadOnly = false;
        if (m_stUnCompressParameter.bCommentModifiable) { // 只有zip格式支持修改注释(注:zip分卷也不支持修改注释)
            if (m_stUnCompressParameter.strFullPath.endsWith(".zip")) {
                /**
                 * 例如123.zip文件，检测123.z01文件是否存在
                 * 如果存在，则认定123.zip是分卷包
                 */
                QFileInfo tmp(m_stUnCompressParameter.strFullPath.left(m_stUnCompressParameter.strFullPath.length() - 2) + "01");
                if (tmp.exists()) {
                    isReadOnly = true;
                }
            } else if (m_stUnCompressParameter.strFullPath.endsWith(".zip.001")) {
                isReadOnly = true;
            } else {
                isReadOnly = false;
            }
        } else {
            isReadOnly = true;
        }

        commentTextedit->setReadOnly(isReadOnly);

        commentTextedit->setPlaceholderText(tr("Enter up to %1 characters").arg(MAXCOMMENTLEN)); // 注释内容不得超过MAXCOMMENTLEN字符
        commentTextedit->setFixedHeight(80);
        commentTextedit->setText(m_comment);
        commentTextedit->setFont(infoFont);

        QString newComment = m_comment;
        connect(commentTextedit, &DTextEdit::textChanged, this, [ & ] {
            newComment = commentTextedit->toPlainText();

            if (newComment.size() > MAXCOMMENTLEN)   //限制最多注释MAXCOMMENTLEN个字
            {
                // 保留前MAXCOMMENTLEN个注释字符
                commentTextedit->setText(newComment.left(MAXCOMMENTLEN));

                //设定鼠标位置，将鼠标放到最后的地方
                QTextCursor cursor = commentTextedit->textCursor();
                cursor.setPosition(MAXCOMMENTLEN);
                commentTextedit->setTextCursor(cursor);
            }
        });

        texteditLayout->setContentsMargins(10, 5, 10, 16);
        texteditLayout->addWidget(commentTextedit, Qt::AlignCenter);

        commentFrame->setLayout(texteditLayout);
        commentDrawer->setContent(commentFrame);

        mainLayout->setContentsMargins(0, 0, 0, 0);
        mainLayout->addLayout(basicInfoLayout);
        mainLayout->addWidget(commentDrawer, 0,  Qt::AlignTop);

        DWidget *widget = new DWidget;
        widget->setLayout(mainLayout);
        if(property(ORDER_JSON).isValid()) {
            if(m_pUnCompressPage) {
                QVariantMap mapdata = m_pUnCompressPage->mapOrderJson();
                if(mapdata.contains(ORDER_EDIT)) {
                    commentTextedit->setEnabled(mapdata.value(ORDER_EDIT).toBool());
                }
            }
        }

        dialog->addContent(widget);
        dialog->move(this->geometry().topLeft().x() + this->width() / 2  - dialog->width() / 2,
                     this->geometry().topLeft().y() + this->height() / 2 - 200); // 200是dialog展开的高度的一半

        // DArrowLineDrawer收缩展开设置大小
        DEnhancedWidget *basicInfoWidget = new DEnhancedWidget(basicInfoDrawer, basicInfoDrawer);
        connect(basicInfoWidget, &DEnhancedWidget::heightChanged, basicInfoWidget, [ = ]() {
            QRect rc = dialog->geometry();
            rc.setHeight(basicInfoDrawer->height() + commentDrawer->height()
                         + widget->contentsMargins().top() + widget->contentsMargins().bottom());
            dialog->setGeometry(rc);
        });

        // comment布局加margin
        DEnhancedWidget *commentWidget = new DEnhancedWidget(commentDrawer, commentDrawer);
        connect(commentWidget, &DEnhancedWidget::heightChanged, commentWidget, [ = ]() {
            QRect rc = dialog->geometry();
            rc.setHeight(basicInfoDrawer->height() + commentDrawer->height() + 70
                         + dialog->contentsMargins().top() + dialog->contentsMargins().bottom());
            dialog->setGeometry(rc);
        });

        int mode = dialog->exec();
        delete dialog;
        // 无按钮 DDialog 关闭(X/ESC)时, DTK6 的 exec() 返回 QDialog::Rejected(0),
        // 旧版 DTK 返回 -1; 两种返回值均视为关闭对话框并确认注释修改
        if ((-1 == mode || QDialog::Rejected == mode) && m_comment != newComment) {
            m_isFirstViewComment = false;
            m_comment = newComment;
            updateArchiveComment();
        }
    }
}

void MainWindow::slotThemeChanged()
{
    m_pTitleWidget->slotThemeChanged();
}

void MainWindow::slotShowShortcutTip()
{
    const QRect &rect = window()->geometry();

    QPoint pos(rect.x() + rect.width() / 2, rect.y() + rect.height() / 2);

    QStringList shortcutString;
    QJsonObject json = creatShorcutJson();

    QString param1 = "-j=" + QString(QJsonDocument(json).toJson());
    QString param2 = "-p=" + QString::number(pos.x()) + "," + QString::number(pos.y());
    shortcutString << param1 << param2;

    QProcess *shortcutViewProcess = new QProcess(this);
    shortcutViewProcess->startDetached("deepin-shortcut-viewer", shortcutString);

    connect(shortcutViewProcess, SIGNAL(finished(int)), shortcutViewProcess, SLOT(deleteLater()));
}

void MainWindow::slotFinishCalculateSize(qint64 size, QString strArchiveFullPath, QList<FileEntry> listAddEntry, CompressOptions stOptions, QList<FileEntry> listAllEntry, QMap<QString, qint64> mapItemSizes, QStringList listFailedItems, QStringList listFailedReasons)
{
    if (StartupType::ST_Compresstozip7z == m_eStartupType) {
        stOptions.iCompressionLevel = 1;
#ifdef DTKCORE_CLASS_DConfigFile
    if(m_pCompressSettingPage->isOrderMode()) {
        DConfig *dconfig = DConfig::create("org.deepin.compressor","org.deepin.compressor.method");
        if(strArchiveFullPath.endsWith("7z")) {
           if(dconfig && dconfig->isValid() && dconfig->keyList().contains("special7zCompressor")){
                int nMethod = dconfig->value("special7zCompressor").toInt();
                stOptions.iCompressionLevel = nMethod;
           }
        } else if (strArchiveFullPath.endsWith("zip")) {
           if(dconfig && dconfig->isValid() && dconfig->keyList().contains("specialZipCompressor")){
                int nMethod = dconfig->value("specialZipCompressor").toInt();
                stOptions.iCompressionLevel = nMethod;
            }
        }
    }
#endif
        m_stCompressParameter.qSize = size;
        stOptions.qTotalSize = m_stCompressParameter.qSize;
        // 调用快捷压缩接口
        if (ArchiveManager::get_instance()->createArchive(listAddEntry, strArchiveFullPath, stOptions, UiTools::APT_Auto)) {
            // 切换进度界面
            m_pProgressPage->setTotalSize(m_stCompressParameter.qSize);
            m_pProgressPage->setPushButtonCheckable(true, true);
            m_pProgressPage->restartTimer();

        } else {
            // 无可用插件
            showErrorMessage(FI_Compress, EI_NoPlugin);
        }
    } else {
        // 调用添加文件接口
        if (ArchiveManager::get_instance()->addFiles(strArchiveFullPath, listAddEntry, stOptions)) {
            // 切换进度界面
            m_pProgressPage->setTotalSize(size);
            m_pProgressPage->setPushButtonCheckable(true, true);
            m_pProgressPage->restartTimer();

            // 设置更新选项
            m_stUpdateOptions.reset();
            m_stUpdateOptions.qSize = size;
            m_stUpdateOptions.listEntry = listAllEntry;
            m_stUpdateOptions.strParentPath = stOptions.strDestination;
            m_stUpdateOptions.eType = UpdateOptions::Add;
        } else {
            // 无可用插件
            showErrorMessage(FI_Add, EI_NoPlugin);
        }
    }

    if (nullptr != m_mywork) {
        m_mywork->deleteLater();
        m_mywork = nullptr;
    }
}

void MainWindow::slotCheckFinished(const QString &strError, const QString &strToolTip)
{
    if (!strError.isEmpty())
        showWarningDialog(strError, strToolTip);

    m_operationtype = Operation_NULL;
    if (ST_Compresstozip7z == m_eStartupType || ST_DragDropAdd == m_eStartupType) {
        delayQuitApp();
    } else {
        m_ePageID = PI_UnCompress;
        refreshPage();
    }
}

TitleWidget::TitleWidget(QWidget *parent):
    QWidget(parent)
{
    initUI();
    initConnection();
}

void TitleWidget::setTitleButtonStyle(bool bVisible, bool bVisible2, DStyle::StandardPixmap pixmap)
{
    switch (pixmap) {
    case DStyle::SP_IncreaseElement: // 列表界面
        m_pTitleButton->setToolTip(tr("Open file"));
        break;
    case DStyle::SP_ArrowLeave:  // 压缩设置界面
        m_pTitleButton->setToolTip(tr("Back"));
        break;
    default:
        break;
    }

    m_pTitleButton->setVisible(bVisible);

    if (bVisible)
        m_pTitleButton->setIcon(pixmap);

    m_pTitleCommentButton->setVisible(bVisible2);

    if (bVisible) {
        setFocusProxy(m_pTitleButton);
    } else {
        setFocusProxy(nullptr);
    }
}

void TitleWidget::setTitleButtonEnable(bool enable)
{
    m_pTitleButton->setEnabled(enable);
}

void TitleWidget::setTitleButtonVisible(bool visible)
{
    m_pTitleButton->setVisible(visible);
}

void TitleWidget::slotThemeChanged()
{
    QIcon icon;
    DGuiApplicationHelper::ColorType themeType = DGuiApplicationHelper::instance()->themeType();
    if (DGuiApplicationHelper::LightType == themeType) {    // 浅色
        icon.addFile(":assets/icons/deepin/builtin/icons/compress_information_15px.svg");
    } else if (DGuiApplicationHelper::DarkType == themeType) {  // 深色
        icon.addFile(":assets/icons/deepin/builtin/icons/compress_information_dark.svg");
    } else {        // 其它默认
        icon.addFile(":assets/icons/deepin/builtin/icons/compress_information_15px.svg");
    }

    m_pTitleCommentButton->setIcon(icon);
}

void TitleWidget::initUI()
{
    // 添加左上角按钮
    m_pTitleButton = new DIconButton(DStyle::SP_IncreaseElement, this);
//    m_pTitleButton->setVisible(false);
    m_pTitleButton->setObjectName("TitleButton");
    m_pTitleButton->setAccessibleName("Title_btn");
    m_pTitleButton->setToolTip(tr("Open file"));

    // 左上角注释信息
    m_pTitleCommentButton = new DIconButton(this);
    m_pTitleCommentButton->setToolTip(tr("File info"));
    slotThemeChanged();

//    m_pTitleCommentButton->setVisible(false);
    m_pTitleCommentButton->setObjectName("CommentButton");
    m_pTitleCommentButton->setAccessibleName("Comment_btn");

    // 左上角按钮布局
    QHBoxLayout *leftLayout = new QHBoxLayout;
    leftLayout->addSpacing(6);
    leftLayout->addWidget(m_pTitleButton);
    leftLayout->addSpacing(5);
    leftLayout->addWidget(m_pTitleCommentButton);
    leftLayout->addStretch();
    leftLayout->setContentsMargins(0, 0, 0, 0);

    this->setFixedWidth(89); // 宽度为：6 + 36 + 5 + 36 + 6，即两个按钮的宽度加上左右间距
    this->setContentsMargins(0, 0, 0, 0);
    this->setLayout(leftLayout);

    setTabOrder(m_pTitleButton, m_pTitleCommentButton);
    setFocusProxy(m_pTitleButton);
}

void TitleWidget::initConnection()
{
    connect(m_pTitleButton, &DIconButton::clicked, this, &TitleWidget::sigTitleClicked);
    connect(m_pTitleCommentButton, &DIconButton::clicked, this, &TitleWidget::sigCommentClicked);
}

UiTools::AssignPluginType MainWindow::determinePluginType(const CompressOptions &options,
                                                         qint64 qMaxFileSize,
                                                         const QString &strMimeType,
                                                         const QString &strArchiveName,
                                                         const QString &strPassword,
                                                         qint64 qTotalSize,
                                                         int iCpuThreads)
{
    bool bUseLibarchive = false;
#ifdef __aarch64__ // 华为arm平台 zip压缩 性能提升
// Qt6 环境下使用 pzip 插件处理 ZIP 压缩，不需要强制使用 libarchive
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Qt5: 保留原有逻辑
    // 最大文件超过50MB使用libarchive
    if (qMaxFileSize > 50 * 1024 * 1024) {
        bUseLibarchive = true;
    }
    // 总大小超过200MB使用libarchive
    else if (qTotalSize > 200 * 1024 * 1024) {
        bUseLibarchive = true;
    }
    // 总大小超过100MB且最大文件超过10MB使用libarchive（处理均匀分布的大文件）
    else if (qTotalSize > 100 * 1024 * 1024 && qMaxFileSize > 10 * 1024 * 1024) {
        bUseLibarchive = true;
    }
    // 大文件占比超过60%使用libarchive
    else if (qTotalSize > 0) {
        double maxFileSizeProportion = static_cast<double>(qMaxFileSize) / static_cast<double>(qTotalSize);
        bUseLibarchive = maxFileSizeProportion > 0.6;
    }
#endif

#else
    bUseLibarchive = false;
#endif

    // 旧逻辑：ZIP 只要有密码就强制使用 libzip（历史原因：pzip 早期不支持加密）。
    // 现状：Qt6 环境已支持通过 pzip（clipzipplugin 调用 pzip-bin）写入 WinZip AES（AE-2），
    // 因此不应再因为"有密码"而强行切回 libzip，否则加密路径永远走不到 pzip。
    bool useLibzipForPassword = false;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    if ("application/zip" == strMimeType && !strPassword.isEmpty()) {
        useLibzipForPassword = true;
    }
#endif

    UiTools::AssignPluginType eType = UiTools::APT_Auto;        // 默认自动选择插件
    if (true == useLibzipForPassword) {
        eType = UiTools::APT_Libzip;
    } else if ((false == options.bSplit) && true == bUseLibarchive && "application/zip" == strMimeType) {
        // 考虑到华为arm平台 zip压缩 性能提升，只针对zip类型的压缩才会考虑到是否特殊处理arm平台，分卷情况不做此处理
        eType = UiTools::APT_Libarchive;
    } else if (options.bSplit && "application/zip" == strMimeType) {
        eType = UiTools::APT_Cli7z;
    } else if ("application/x-compressed-tar" == strMimeType && strArchiveName.endsWith("tar.gz")) {
        if (1 == iCpuThreads) {
            // 针对单线程的tar.gz，使用gzip默认方式进行压缩
            eType = UiTools::APT_Libarchive;
        } else {
            // 针对多线程的tar.gz，使用pigz进行压缩，提高性能
            eType = UiTools::APT_Libpigz;
        }
    }

    return eType;
}

QStringList MainWindow::generateBatchTargetPaths(const QStringList &listFiles,
                                             const QString &strSuffix,
                                             const QString &strTargetDir)
{
    QSet<QString> setSourcePaths;
    for (const QString &strFile : listFiles) {
        setSourcePaths.insert(normalizedPathForCompare(strFile));
    }

    QSet<QString> setAssignedTargets;
    QStringList listTargetPaths;
    for (const QString &strFile : listFiles) {
        QFileInfo info(strFile);
        QString strBaseName;
        if (info.isDir()) {
            strBaseName = info.fileName();
        } else {
            // 仅剥离已知归档后缀，避免 report.v2.txt 被误命名为 report.7z
            const QString strStripped = stripKnownArchiveSuffix(info.fileName());
            strBaseName = strStripped.isEmpty() ? info.completeBaseName() : strStripped;
            if (strBaseName.isEmpty()) {
                strBaseName = info.fileName();
            }
        }
        strBaseName = strBaseName.left(FILE_TRUNCATION_LENGTH);
        const QString strDir = strTargetDir.isEmpty() ? info.path() : strTargetDir;
        QString strCandidate = strDir + QDir::separator() + strBaseName + strSuffix;
        int iSeq = 1;
        while (setSourcePaths.contains(normalizedPathForCompare(strCandidate))
               || setAssignedTargets.contains(normalizedPathForCompare(strCandidate))) {
            strCandidate = strDir + QDir::separator() + strBaseName + "_"
                    + QString::number(iSeq) + strSuffix;
            ++iSeq;
        }
        setAssignedTargets.insert(normalizedPathForCompare(strCandidate));
        listTargetPaths << strCandidate;
    }
    return listTargetPaths;
}

bool MainWindow::resolveBatchTargetConflicts(QStringList &listFiles,
                                             QStringList &listTargetPaths,
                                             QList<FileEntry> *listEntries,
                                             bool bSplit,
                                             BatchConflictResult *pResult)
{
    if (pResult) {
        pResult->listSkippedItems.clear();
        pResult->listSkippedReasons.clear();
        pResult->listOverwriteTargets.clear();
    }
    if (listFiles.size() != listTargetPaths.size()) {
        return false;
    }
    if (listEntries && listEntries->size() != listFiles.size()) {
        listEntries = nullptr;
    }

    QSet<QString> setSourcePaths;
    QStringList listSourceDirs;
    for (const QString &strFile : listFiles) {
        setSourcePaths.insert(normalizedPathForCompare(strFile));
        if (QFileInfo(strFile).isDir()) {
            listSourceDirs << strFile;
        }
    }

    QStringList listResolvedFiles;
    QStringList listResolvedTargets;
    QList<FileEntry> listResolvedEntries;
    QSet<QString> setResolvedTargets;
    Overwrite_Result eApplyAllResult = OR_Cancel;
    bool bApplyAll = false;

    for (int i = 0; i < listFiles.size(); ++i) {
        const QString strSourceFile = listFiles.at(i);
        const QString strTargetPath = listTargetPaths.at(i);
        const QString strTargetNorm = normalizedPathForCompare(strTargetPath);
        const QString strTargetName = QFileInfo(strTargetPath).fileName();

        if (setSourcePaths.contains(strTargetNorm)) {
            if (pResult) {
                pResult->listSkippedItems << strSourceFile;
                pResult->listSkippedReasons << tr("The name is the same as that of the compressed archive, please use another one");
            }
            continue;
        }
        bool bInsideSourceDir = false;
        for (const QString &strSourceDir : listSourceDirs) {
            if (isPathInsideDirectory(strTargetPath, strSourceDir)) {
                bInsideSourceDir = true;
                break;
            }
        }
        if (bInsideSourceDir) {
            if (pResult) {
                pResult->listSkippedItems << strSourceFile;
                pResult->listSkippedReasons << tr("Failed to create file");
            }
            continue;
        }
        if (setResolvedTargets.contains(strTargetNorm)) {
            if (pResult) {
                pResult->listSkippedItems << strSourceFile;
                pResult->listSkippedReasons << tr("The name already exists");
            }
            continue;
        }

        const QStringList listExisting = BatchCreateJob::existingTargetFiles(strTargetPath, bSplit);
        bool bExistingIsSource = false;
        bool bExistingIsDir = false;
        for (const QString &strExisting : listExisting) {
            if (setSourcePaths.contains(normalizedPathForCompare(strExisting))) {
                bExistingIsSource = true;
                break;
            }
            if (QFileInfo(strExisting).isDir()) {
                bExistingIsDir = true;
            }
        }
        if (bExistingIsSource) {
            if (pResult) {
                pResult->listSkippedItems << strSourceFile;
                pResult->listSkippedReasons << tr("The name is the same as that of the compressed archive, please use another one");
            }
            continue;
        }
        if (bExistingIsDir) {
            if (pResult) {
                pResult->listSkippedItems << strSourceFile;
                pResult->listSkippedReasons << tr("Failed to replace the existing archive file");
            }
            continue;
        }

        if (!listExisting.isEmpty()) {
            Overwrite_Result eResult = eApplyAllResult;
            if (!bApplyAll) {
                OverwriteQueryDialog dialog(this);
                dialog.showDialog(strTargetName);
                eResult = dialog.getDialogResult();
                bApplyAll = dialog.getApplyAll();
                if (bApplyAll && OR_Cancel != eResult) {
                    eApplyAllResult = eResult;
                }
            }

            if (OR_Skip == eResult) {
                qCInfo(appLog) << "User skipped conflicting archive:" << strTargetPath;
                if (pResult) {
                    pResult->listSkippedItems << strSourceFile;
                    pResult->listSkippedReasons << tr("Skip");
                }
                continue;
            }
            if (OR_Overwrite != eResult) {
                qCInfo(appLog) << "Batch conflict resolution canceled";
                return false;
            }
            bool bReplaceFailed = false;
            for (const QString &strExisting : listExisting) {
                if (QFileInfo(strExisting).isDir()) {
                    showWarningDialog(tr("Failed to replace the existing archive file"));
                    if (pResult) {
                        pResult->listSkippedItems << strSourceFile;
                        pResult->listSkippedReasons << tr("Failed to replace the existing archive file");
                    }
                    bReplaceFailed = true;
                    break;
                }
            }
            if (bReplaceFailed) {
                continue;
            }
            if (pResult) {
                pResult->listOverwriteTargets << strTargetPath;
            }
        }

        listResolvedFiles << strSourceFile;
        listResolvedTargets << strTargetPath;
        if (listEntries) {
            listResolvedEntries << listEntries->at(i);
        }
        setResolvedTargets.insert(strTargetNorm);
    }

    listFiles = listResolvedFiles;
    listTargetPaths = listResolvedTargets;
    if (listEntries) {
        *listEntries = listResolvedEntries;
    }
    return true;
}

QString MainWindow::buildBatchFailureDetail(int iSuccessCount,
                                            int iFailedCount,
                                            const QStringList &listFailedItems,
                                            const QStringList &listFailedReasons) const
{
    QString strSummary = tr("Success: %1 item(s), Failed: %2 item(s)")
            .arg(iSuccessCount).arg(iFailedCount);
    if (!listFailedItems.isEmpty()) {
        strSummary += "\n" + tr("Failed items:");
        for (int i = 0; i < listFailedItems.size(); ++i) {
            strSummary += QString("\n  - %1 (%2)")
                    .arg(listFailedItems[i])
                    .arg(listFailedReasons.value(i, tr("Unknown")));
        }
    }
    return strSummary;
}

void MainWindow::showBatchFailurePage(int iSuccessCount,
                                      const QStringList &listFailedItems,
                                      const QStringList &listFailedReasons,
                                      bool bQuitIfQuick)
{
    if (0 != m_iCompressedWatchTimerID) {
        killTimer(m_iCompressedWatchTimerID);
        m_iCompressedWatchTimerID = 0;
    }
    m_iBatchSuccessCount = iSuccessCount;
    m_iBatchFailedCount = listFailedItems.size();
    m_listBatchFailedItems = listFailedItems;
    m_listBatchFailedReasons = listFailedReasons;
    m_listBatchSuccessPaths.clear();
    cleanupCompressAliasEntries();
    showErrorMessage(FI_Compress, EI_CreatArchiveFailed, false);
    m_pFailurePage->setFailureDetail(buildBatchFailureDetail(iSuccessCount, m_iBatchFailedCount,
                                                             listFailedItems, listFailedReasons));
    Q_UNUSED(bQuitIfQuick);
}

void MainWindow::slotBatchSummary(int iSuccessCount, int iFailedCount,
                                  const QStringList &listFailedItems,
                                  const QStringList &listFailedReasons,
                                  const QStringList &listSuccessPaths)
{
    m_iBatchSuccessCount = iSuccessCount;
    m_listBatchSuccessPaths = listSuccessPaths;
    m_listBatchFailedItems = listFailedItems;
    m_listBatchFailedReasons = listFailedReasons;
    m_iBatchFailedCount = iFailedCount;
}

void MainWindow::slotBatchFinishCalculateSize(
    qint64 qTotalSize, QString strArchiveFullPath,
    QList<FileEntry> listAddEntry, CompressOptions stOptions,
    QList<FileEntry> listAllEntry,
    QMap<QString, qint64> mapItemSizes,
    QStringList listFailedItems,
    QStringList listFailedReasons)
{
    Q_UNUSED(strArchiveFullPath);
    Q_UNUSED(listAddEntry);
    Q_UNUSED(stOptions);
    Q_UNUSED(listAllEntry);

    QStringList listAllFailedItems = m_stBatchCreateParam.listSkippedItems + listFailedItems;
    QStringList listAllFailedReasons = m_stBatchCreateParam.listSkippedReasons + listFailedReasons;

    QStringList listValidFiles;
    QStringList listValidTargets;
    QList<FileEntry> listValidEntries;
    QMap<QString, qint64> mapValidSizes;
    qint64 qBatchTotalSize = qTotalSize;
    const bool bSplitSupported = m_stBatchCreateParam.options.bSplit
            && (m_stBatchCreateParam.strMimeType.contains("zip")
                || m_stBatchCreateParam.strMimeType.contains("7z"));
    const qint64 qVolumeBytes = qint64(m_stBatchCreateParam.options.iVolumeSize) * 1024;

    for (int i = 0; i < m_stBatchCreateParam.listFiles.size(); ++i) {
        const QString &strFile = m_stBatchCreateParam.listFiles[i];
        if (!mapItemSizes.contains(strFile) || i >= m_stBatchCreateParam.listTargetPaths.size()) {
            continue;
        }
        const qint64 qItemSize = mapItemSizes.value(strFile);
        if (bSplitSupported && qVolumeBytes > 0 && qItemSize > 0
                && ((qItemSize + qVolumeBytes - 1) / qVolumeBytes) > 200) {
            listAllFailedItems << strFile;
            listAllFailedReasons << tr("Too many volumes, please change and retry");
            qBatchTotalSize = qMax<qint64>(0, qBatchTotalSize - qItemSize);
            continue;
        }

        listValidFiles << strFile;
        listValidTargets << m_stBatchCreateParam.listTargetPaths[i];
        mapValidSizes[strFile] = qItemSize;

        FileEntry entry;
        if (i < m_stBatchCreateParam.listEntries.size()) {
            entry = m_stBatchCreateParam.listEntries.at(i);
        }
        entry.strFullPath = strFile;
        entry.strFileName = QFileInfo(strFile).fileName();
        entry.isDirectory = QFileInfo(strFile).isDir();
        entry.qSize = qItemSize;
        listValidEntries << entry;
    }

    if (listValidFiles.isEmpty()) {
        showBatchFailurePage(0, listAllFailedItems, listAllFailedReasons,
                             StartupType::ST_Compresstozip7z == m_eStartupType);
        m_operationtype = Operation_NULL;
        if (nullptr != m_mywork) {
            m_mywork->deleteLater();
            m_mywork = nullptr;
        }
        return;
    }

    // 复用与单包压缩相同的插件选择逻辑
    qint64 qMaxFileSize = 0;
    for (auto it = mapValidSizes.constBegin(); it != mapValidSizes.constEnd(); ++it) {
        if (it.value() > qMaxFileSize) {
            qMaxFileSize = it.value();
        }
    }

    const UiTools::AssignPluginType eType = determinePluginType(
                m_stBatchCreateParam.options,
                qMaxFileSize,
                m_stBatchCreateParam.strMimeType,
                QStringLiteral("batch") + m_stBatchCreateParam.strSuffix,
                m_stBatchCreateParam.options.strPassword,
                qBatchTotalSize,
                m_stBatchCreateParam.options.iCPUTheadNum);

    // 批量模式下若列表项被重命名，按别名复制临时文件后压缩，保持归档内部名称与单包一致
    const QStringList listOriginalValidFiles = listValidFiles;
    if (!prepareCompressAliasEntries(listValidEntries)) {
        cleanupCompressAliasEntries();
        QStringList listFailed = listAllFailedItems;
        QStringList listReasons = listAllFailedReasons;
        for (const QString &strFile : listOriginalValidFiles) {
            listFailed << strFile;
            listReasons << tr("Failed");
        }
        showBatchFailurePage(0, listFailed, listReasons,
                             StartupType::ST_Compresstozip7z == m_eStartupType);
        m_operationtype = Operation_NULL;
        if (nullptr != m_mywork) {
            m_mywork->deleteLater();
            m_mywork = nullptr;
        }
        return;
    }

    QStringList listEffectiveFiles;
    QMap<QString, qint64> mapEffectiveSizes;
    for (int i = 0; i < listOriginalValidFiles.size(); ++i) {
        const QString strOriginalPath = listOriginalValidFiles.at(i);
        const QString strEffectivePath = listValidEntries.at(i).strFullPath;
        listEffectiveFiles << strEffectivePath;
        mapEffectiveSizes[strEffectivePath] = mapValidSizes.value(strOriginalPath);
    }

    m_pProgressPage->setProgressType(PT_Compress);
    m_pProgressPage->setTotalSize(qBatchTotalSize);
    m_pProgressPage->setArchiveName(tr("Batch compress"));
    m_pProgressPage->restartTimer();
    m_pProgressPage->setPushButtonCheckable(true, true);
    m_ePageID = PI_CompressProgress;
    refreshPage();

    if (!ArchiveManager::get_instance()->batchCreateArchives(
            listEffectiveFiles, listValidTargets, m_stBatchCreateParam.options,
            eType, qBatchTotalSize, mapEffectiveSizes,
            listAllFailedItems, listAllFailedReasons,
            listOriginalValidFiles, m_stBatchCreateParam.listOverwriteTargets)) {
        qCWarning(appLog) << "batchCreateArchives failed to start";
        cleanupCompressAliasEntries();
        QStringList listFailed = listAllFailedItems;
        QStringList listReasons = listAllFailedReasons;
        for (const QString &strFile : listOriginalValidFiles) {
            listFailed << strFile;
            listReasons << tr("Failed");
        }
        showBatchFailurePage(0, listFailed, listReasons,
                             StartupType::ST_Compresstozip7z == m_eStartupType);
        m_operationtype = Operation_NULL;
    }

    if (nullptr != m_mywork) {
        m_mywork->deleteLater();
        m_mywork = nullptr;
    }
}
