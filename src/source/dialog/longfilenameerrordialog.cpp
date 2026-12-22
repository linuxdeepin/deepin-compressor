// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "longfilenameerrordialog.h"
#include "uitools.h"
#include "common.h"
#include "common/ddlog.h"

#include <DWidget>
#include <DFontSizeManager>

#include <QVBoxLayout>
#include <QFontMetrics>
#include <QStorageInfo>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>

#ifdef DTKCORE_CLASS_DConfigFile
#include <DConfig>
DCORE_USE_NAMESPACE
#endif

LongFileNameErrorDialog::LongFileNameErrorDialog(const QString &fileName, const QString &targetPath, QWidget *parent, int fileCount)
    : DDialog(parent)
    , m_fileName(fileName)
    , m_targetPath(targetPath.isEmpty() ? QDir::homePath() : targetPath)
    , m_scenario(ScenarioA_ULnfsOff)
    , m_enableBtnIndex(-1)
    , m_addToDefaultsBtnIndex(-1)
    , m_fileCount(fileCount < 1 ? 1 : fileCount)
{
    qCDebug(appLog) << "LongFileNameErrorDialog created, file:" << fileName << "target:" << targetPath;

    setFixedWidth(380);
    setTitle(tr("Long filename or directory level exceeds the limit"));
    QPixmap pixmap = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_warning_32px.svg", QSize(32, 32));
    setIcon(pixmap);

    // 确定弹窗场景：FAT32 优先检测（FAT32 无论是否开启 ulnfs 均不支持长文件名）
    bool targetOnFat32 = isTargetOnFat32();
    bool ulfsEnabled = isUlfsEnabled();
    bool targetOnLnfs = isTargetOnLnfs();

    if (targetOnFat32) {
        // 目标在 FAT32 分区 → 外接分区受限
        m_scenario = ScenarioC_TargetOnFat32;
    } else if (!ulfsEnabled) {
        // ulnfs 未开启 → 场景 A
        m_scenario = ScenarioA_ULnfsOff;
    } else if (targetOnLnfs) {
        // ulnfs 已开启且目标在 ulnfs 上 → 不应到达此对话框，兜底为场景 B
        m_scenario = ScenarioB_ULnfsOnNotRestarted;
    } else {
        // ulnfs 已开启但目标不在 ulnfs 上
        if (isTargetInDefaults()) {
            // 目标在 ulnfs.defaults 范围内（如 $HOME）但不在 ulnfs 上 → 未重启生效
            m_scenario = ScenarioB_ULnfsOnNotRestarted;
        } else {
            // 目标在额外挂载盘等非默认支持目录
            m_scenario = ScenarioD_TargetOnOtherMount;
        }
    }

    setupUI();
}

LongFileNameErrorDialog::~LongFileNameErrorDialog()
{
    qCDebug(appLog) << "LongFileNameErrorDialog destroyed";
}

bool LongFileNameErrorDialog::isUlfsEnabled() const
{
#ifdef DTKCORE_CLASS_DConfigFile
    DConfig *dconfig = DConfig::create("org.deepin.dlnfs", "org.deepin.dlnfs");
    bool enabled = false;
    if (dconfig && dconfig->isValid() && dconfig->keyList().contains("ulnfs")) {
        enabled = dconfig->value("ulnfs").toBool();
    }
    if (dconfig) {
        delete dconfig;
    }
    return enabled;
#else
    return false;
#endif
}

bool LongFileNameErrorDialog::isTargetOnLnfs() const
{
    Common common;
    return common.isSubpathOfLnfs(m_targetPath);
}

QStringList LongFileNameErrorDialog::getUlfsDefaults() const
{
    QStringList defaults;
#ifdef DTKCORE_CLASS_DConfigFile
    DConfig *dconfig = DConfig::create("org.deepin.dlnfs", "org.deepin.dlnfs");
    if (dconfig && dconfig->isValid() && dconfig->keyList().contains("ulnfs.defaults")) {
        defaults = dconfig->value("ulnfs.defaults").toStringList();
    }
    if (dconfig) {
        delete dconfig;
    }
#endif
    QStringList expanded;
    for (const QString &dir : defaults) {
        QString expandedDir = dir;
        if (expandedDir.contains("$HOME")) {
            expandedDir.replace("$HOME", QDir::homePath());
        }
        if (!expandedDir.isEmpty()) {
            expanded << expandedDir;
        }
    }
    if (expanded.isEmpty()) {
        expanded << QDir::homePath();
    }
    return expanded;
}

bool LongFileNameErrorDialog::isTargetInDefaults() const
{
    QStringList defaults = getUlfsDefaults();
    QString cleanTarget = QDir::cleanPath(m_targetPath);
    for (const QString &dir : defaults) {
        QString cleanDir = QDir::cleanPath(dir);
        if (cleanTarget.startsWith(cleanDir + "/") || cleanTarget == cleanDir) {
            return true;
        }
    }
    return false;
}

bool LongFileNameErrorDialog::isTargetOnFat32() const
{
    QStorageInfo storage(m_targetPath);
    QByteArray fsType = storage.fileSystemType();
    qCInfo(appLog) << "Target filesystem type:" << fsType << "for path:" << m_targetPath;
    return (fsType == "vfat" || fsType == "fat" || fsType == "fat32" || fsType == "exfat");
}

LongFileNameErrorDialog::Scenario LongFileNameErrorDialog::currentScenario() const
{
    return m_scenario;
}

void LongFileNameErrorDialog::setupUI()
{
    DLabel *pDesLbl = new DLabel(this);
    pDesLbl->setObjectName("DescriptionLabel");
    pDesLbl->setFixedWidth(340);
    pDesLbl->setForegroundRole(DPalette::ToolTipText);
    DFontSizeManager::instance()->bind(pDesLbl, DFontSizeManager::T6, QFont::Medium);
    pDesLbl->setAlignment(Qt::AlignCenter);
    pDesLbl->setWordWrap(true);

    DLabel *pFileLbl = new DLabel(this);
    pFileLbl->setObjectName("FileNameLabel");
    pFileLbl->setFixedWidth(340);
    pFileLbl->setForegroundRole(DPalette::ToolTipText);
    DFontSizeManager::instance()->bind(pFileLbl, DFontSizeManager::T8);
    pFileLbl->setAlignment(Qt::AlignCenter);

    if (!m_fileName.isEmpty()) {
        pFileLbl->setToolTip(m_fileName);
        QFontMetrics fm(pFileLbl->font());
        pFileLbl->setText(fm.elidedText(m_fileName, Qt::ElideMiddle, 320));
    } else {
        pFileLbl->setVisible(false);
    }

    // 多文件超限时显示「共 N 个文件超限」
    DLabel *pCountLbl = nullptr;
    if (m_fileCount > 1) {
        pCountLbl = new DLabel(this);
        pCountLbl->setObjectName("FileCountLabel");
        pCountLbl->setFixedWidth(340);
        pCountLbl->setForegroundRole(DPalette::ToolTipText);
        DFontSizeManager::instance()->bind(pCountLbl, DFontSizeManager::T8);
        pCountLbl->setAlignment(Qt::AlignCenter);
        pCountLbl->setText(tr("A total of %1 file(s) exceed the length limit").arg(m_fileCount));
    }

    switch (m_scenario) {
    case ScenarioA_ULnfsOff: {
        pDesLbl->setText(tr("The file name or directory level is too long. Long filename support is not enabled. You can enable it and restart to take effect."));
        m_enableBtnIndex = addButton(tr("Enable long filename support"), false, ButtonRecommend);
        addButton(tr("Close"), true, ButtonNormal);
        break;
    }
    case ScenarioB_ULnfsOnNotRestarted: {
        pDesLbl->setText(tr("Long filename support has been enabled. Please restart your computer for it to take effect."));
        addButton(tr("Restart now"), false, ButtonRecommend);
        addButton(tr("Close"), true, ButtonNormal);
        break;
    }
    case ScenarioC_TargetOnFat32: {
        pDesLbl->setText(tr("The target partition (FAT32) does not support long filenames. Please extract to a supported directory such as your home directory."));
        addButton(tr("Close"), true, ButtonNormal);
        break;
    }
    case ScenarioD_TargetOnOtherMount: {
        pDesLbl->setText(tr("The target directory is not in the long filename support range. You can add it to the support range and restart to take effect."));
        m_addToDefaultsBtnIndex = addButton(tr("Add to support range"), false, ButtonRecommend);
        addButton(tr("Close"), true, ButtonNormal);
        break;
    }
    }

    addContent(pDesLbl, Qt::AlignHCenter);
    addContent(pFileLbl, Qt::AlignHCenter);
    if (pCountLbl) {
        addContent(pCountLbl, Qt::AlignHCenter);
    }
}

void LongFileNameErrorDialog::enableUlfsAndAddDefaults()
{
#ifdef DTKCORE_CLASS_DConfigFile
    DConfig *dconfig = DConfig::create("org.deepin.dlnfs", "org.deepin.dlnfs");
    if (dconfig && dconfig->isValid()) {
        if (dconfig->keyList().contains("ulnfs")) {
            dconfig->setValue("ulnfs", true);
        }
        // 如果目标路径不在 ulnfs.defaults 范围内，追加目标挂载点
        if (dconfig->keyList().contains("ulnfs.defaults") && !isTargetInDefaults()) {
            QStringList defaults = dconfig->value("ulnfs.defaults").toStringList();
            // 获取目标路径的挂载点，过滤根目录 "/" 避免将根文件系统写入 ulnfs.defaults
            QStorageInfo storage(m_targetPath);
            QString mountPoint = storage.rootPath();
            if (!mountPoint.isEmpty() && mountPoint != "/" && !defaults.contains(mountPoint)) {
                defaults << mountPoint;
                dconfig->setValue("ulnfs.defaults", defaults);
                qCInfo(appLog) << "Added mount point to ulnfs.defaults:" << mountPoint;
            }
        }
    }
    if (dconfig) {
        delete dconfig;
    }
#endif
}

int LongFileNameErrorDialog::showDialog()
{
    int result = exec();

    // 场景 A：点击「开启长文件名支持」按钮
    if (m_scenario == ScenarioA_ULnfsOff && result == m_enableBtnIndex) {
        enableUlfsAndAddDefaults();
        showRestartDialog();
    }

    // 场景 D：点击「添加到支持范围」按钮
    if (m_scenario == ScenarioD_TargetOnOtherMount && result == m_addToDefaultsBtnIndex) {
        enableUlfsAndAddDefaults();
        showRestartDialog();
    }

    // 场景 B：点击「立即重启」按钮
    if (m_scenario == ScenarioB_ULnfsOnNotRestarted && result == 0) {
        requestReboot();
    }

    return result;
}

int LongFileNameErrorDialog::showRestartDialog()
{
    DDialog restartDialog(this);
    restartDialog.setFixedWidth(380);
    restartDialog.setTitle(tr("Restart required"));
    QPixmap pixmap = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_warning_32px.svg", QSize(32, 32));
    restartDialog.setIcon(pixmap);

    DLabel *pDesLbl = new DLabel(&restartDialog);
    pDesLbl->setFixedWidth(340);
    pDesLbl->setForegroundRole(DPalette::ToolTipText);
    DFontSizeManager::instance()->bind(pDesLbl, DFontSizeManager::T6, QFont::Medium);
    pDesLbl->setAlignment(Qt::AlignCenter);
    pDesLbl->setWordWrap(true);
    pDesLbl->setText(tr("Long filename support has been enabled. Please restart your computer for it to take effect. Do you want to restart now?"));
    restartDialog.addContent(pDesLbl, Qt::AlignHCenter);

    restartDialog.addButton(tr("Restart now"), false, ButtonRecommend);
    restartDialog.addButton(tr("Restart later"), true, ButtonNormal);

    int restartResult = restartDialog.exec();
    if (restartResult == 0) {
        requestReboot();
    }
    return restartResult;
}

bool LongFileNameErrorDialog::requestReboot()
{
    qCInfo(appLog) << "Requesting system reboot via login1 DBus";
    QDBusInterface login1("org.freedesktop.login1",
                          "/org/freedesktop/login1",
                          "org.freedesktop.login1.Manager",
                          QDBusConnection::systemBus());
    if (login1.isValid()) {
        QDBusReply<void> reply = login1.call("Reboot", true);
        if (!reply.isValid()) {
            qCWarning(appLog) << "Failed to request reboot:" << reply.error();
            DDialog errorDialog(this);
            errorDialog.setFixedWidth(380);
            errorDialog.setTitle(tr("Restart failed"));
            errorDialog.addContent(new DLabel(tr("Failed to restart the system. Please restart manually."), &errorDialog), Qt::AlignHCenter);
            errorDialog.addButton(tr("OK"), true, ButtonNormal);
            errorDialog.exec();
            return false;
        }
        return true;
    } else {
        qCWarning(appLog) << "login1 DBus interface is not valid";
        DDialog errorDialog(this);
        errorDialog.setFixedWidth(380);
        errorDialog.setTitle(tr("Restart failed"));
        errorDialog.addContent(new DLabel(tr("Failed to restart the system. Please restart manually."), &errorDialog), Qt::AlignHCenter);
        errorDialog.addButton(tr("OK"), true, ButtonNormal);
        errorDialog.exec();
        return false;
    }
}
