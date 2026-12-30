// Copyright (C) 2019-2026 ~ 2026 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "batchjob.h"
#include "uitools.h"
#include "singlejob.h"
#include "common/ddlog.h"

#include <QDir>
#include <QFile>
#include <QDebug>
#include <QTimer>
#include <QSet>
#include <QUuid>
#include <QPointer>
#include <QThread>

BatchJob::BatchJob(QObject *parent)
    : ArchiveJob(parent)
{
    qCDebug(appLog) << "BatchJob instance created";
}

BatchJob::~BatchJob()
{
    qCDebug(appLog) << "BatchJob instance destroyed";
    clearSubjobs();
}

bool BatchJob::addSubjob(ArchiveJob *job)
{
    qCDebug(appLog) << "Adding subjob to BatchJob";
    if (nullptr == job || m_listSubjobs.contains(job)) {
        qCWarning(appLog) << "Cannot add subjob - null job or already exists";
        return false;
    }

    job->setParent(this);
    m_listSubjobs.append(job);
    qCDebug(appLog) << "Subjob added successfully, total subjobs:" << m_listSubjobs.count();
    return true;
}

bool BatchJob::removeSubjob(ArchiveJob *job)
{
    qCDebug(appLog) << "Removing subjob from BatchJob";
    if (m_listSubjobs.removeAll(job) > 0) {
        job->setParent(nullptr);
        delete job;
        qCDebug(appLog) << "Subjob removed successfully, remaining subjobs:" << m_listSubjobs.count();
        return true;
    }

    qCWarning(appLog) << "Failed to remove subjob - not found";
    return false;
}

void BatchJob::removeSubjobFromList(ArchiveJob *job)
{
    qCDebug(appLog) << "Removing subjob from list only (no delete):" << job;
    m_listSubjobs.removeAll(job);
    if (m_pCurJob == job) {
        m_pCurJob = nullptr;
    }
}

bool BatchJob::hasSubjobs() const
{
    qCDebug(appLog) << "Checking if BatchJob has subjobs, count:" << m_listSubjobs.count();
    return !m_listSubjobs.isEmpty();
}

const QList<ArchiveJob *> &BatchJob::subjobs() const
{
    // qCDebug(appLog) << "Getting subjobs list, count:" << m_listSubjobs.count();
    return m_listSubjobs;
}

void BatchJob::clearSubjobs()
{
    qCDebug(appLog) << "Clearing all subjobs, count:" << m_listSubjobs.count();
    Q_FOREACH (ArchiveJob *job, m_listSubjobs) {
        job->setParent(nullptr);
        delete job;
    }

    m_listSubjobs.clear();
    qCDebug(appLog) << "All subjobs cleared";
}

void BatchJob::doPause()
{
    qCDebug(appLog) << "Pausing BatchJob";
    // 调用子job暂停接口
    if (m_pCurJob) {
        qCDebug(appLog) << "Pausing current subjob";
        m_pCurJob->doPause();
    } else {
        qCWarning(appLog) << "No current subjob to pause";
    }
}

void BatchJob::doContinue()
{
    qCDebug(appLog) << "Continuing BatchJob";
    // 调用子job继续接口
    if (m_pCurJob) {
        qCDebug(appLog) << "Continuing current subjob";
        m_pCurJob->doContinue();
    } else {
        qCWarning(appLog) << "No current subjob to continue";
    }
}

bool BatchJob::status()
{
    qCDebug(appLog) << "Getting BatchJob status";
    // 调用子job继续接口
    if (m_pCurJob) {
        return m_pCurJob->status();
    }

    qCWarning(appLog) << "No current subjob to get status";
    return false;
}

BatchExtractJob::BatchExtractJob(QObject *parent)
    : BatchJob(parent)
{
    qCDebug(appLog) << "BatchExtractJob instance created";
    m_eJobType = JT_BatchExtract;
}

BatchExtractJob::~BatchExtractJob()
{
    // qCDebug(appLog) << "BatchExtractJob instance destroyed";
}

void BatchExtractJob::start()
{
    qCDebug(appLog) << "Starting batch extraction with" << subjobs().count() << "jobs";
    if (subjobs().count() == 0) {
        qCWarning(appLog) << "No subjobs to start";
        return;
    }

    m_iCurArchiveIndex = 0;
    m_pCurJob = subjobs().at(0);
    qCDebug(appLog) << "Starting first subjob";
    m_pCurJob->start();
}

void BatchExtractJob::setExtractPath(const QString &strPath/*, bool bAutoCreatDir*/)
{
    qCDebug(appLog) << "Setting extract path to:" << strPath;
    m_strExtractPath = strPath;
//    m_bAutoCreatDir = bAutoCreatDir;
}

bool BatchExtractJob::setArchiveFiles(const QStringList &listFile)
{
    qCDebug(appLog) << "Setting archive files list, count:" << listFile.count();
    m_listFiles = listFile;
    m_qBatchTotalSize = 0;
    m_iArchiveCount = m_listFiles.count();

    bool bResult = false;
    // 创建解压元素
    foreach (QString strFileName, listFile) {
        QFileInfo fileInfo(strFileName);
        qCDebug(appLog) << "Processing archive file:" << fileInfo.fileName();
        if (addExtractItem(fileInfo)) {
            bResult = true;
            // 计算压缩包总大小
            m_qBatchTotalSize += fileInfo.size();
            qCDebug(appLog) << "Added extract item for:" << fileInfo.fileName();
        } else {
            qCWarning(appLog) << "Failed to add extract item for:" << fileInfo.fileName();
        }
    }

    qCDebug(appLog) << "Total batch size:" << m_qBatchTotalSize << "bytes";
    return bResult;
}

bool BatchExtractJob::addExtractItem(const QFileInfo &fileInfo)
{
    qCDebug(appLog) << "Adding extract item for file:" << fileInfo.fileName();
    QString strName = fileInfo.filePath();
    UnCompressParameter::SplitType eType = UnCompressParameter::ST_No;
    UiTools::transSplitFileName(strName, eType);
    UiTools::AssignPluginType ePluginType = (UnCompressParameter::ST_Zip == eType) ?
                                            (UiTools::AssignPluginType::APT_Cli7z) : (UiTools::AssignPluginType::APT_Auto);
    qCDebug(appLog) << "Creating interface for extract item";
    ReadOnlyArchiveInterface *pIface = UiTools::createInterface(fileInfo.filePath(), false, ePluginType);

    if (pIface) {
        qCDebug(appLog) << "Interface created successfully, setting up extraction options";
        // 创建解压参数
        ExtractionOptions stOptions;
        stOptions.strTargetPath = m_strExtractPath;

        // 自动创建文件夹的名称（去除中间带.的文件夹名称）
        QString strpath = "";
        strpath = UiTools::handleFileName(fileInfo.filePath());
//        if (fileInfo.filePath().contains(".tar.")) {
//            strpath = strpath.remove(".tar"); // 类似tar.gz压缩文件，创建文件夹的时候移除.tar
//        } else if (fileInfo.filePath().contains(".7z.")) {
//            strpath = strpath.remove(".7z"); // 7z分卷文件，创建文件夹的时候移除.7z
//        } else if (fileInfo.filePath().contains(".part01.rar")) {
//            strpath = strpath.remove(".part01"); // tar分卷文件，创建文件夹的时候移除part01
//        } else if (fileInfo.filePath().contains(".part1.rar")) {
//            strpath = strpath.remove(".part1"); // rar分卷文件，创建文件夹的时候移除.part1
//        } else if (fileInfo.filePath().contains(".zip.")) {
//            strpath = strpath.remove(".zip"); // zip分卷文件，创建文件夹的时候移除.zip
//        }


        stOptions.strTargetPath += QDir::separator() + strpath; // 批量解压自动创建文件夹
        stOptions.qComressSize = fileInfo.size();
        stOptions.bExistList = false;
        stOptions.bAllExtract = true;
        stOptions.bBatchExtract = true;
        // tar.7z特殊处理，右键解压缩到当前文件夹使用cli7zplugin
        if (strName.endsWith(QLatin1String(".tar.7z"))
                && determineMimeType(strName).name() == QLatin1String("application/x-7z-compressed")) {
            qCDebug(appLog) << "Detected tar.7z archive, using special handling";
            stOptions.bTar_7z = true;
            ePluginType = UiTools::AssignPluginType::APT_Cli7z;
        }

        pIface->setParent(this);    // 跟随BatchExtractJob释放
        if (!stOptions.bTar_7z) {
            qCDebug(appLog) << "Creating ExtractJob for regular archive";
            ExtractJob *pExtractJob = new ExtractJob(QList<FileEntry>(), pIface, stOptions);
            connect(pExtractJob, &ExtractJob::signalprogress, this, &BatchExtractJob::slotHandleSingleJobProgress);
            connect(pExtractJob, &ExtractJob::signalCurFileName, this, &BatchExtractJob::slotHandleSingleJobCurFileName);
            connect(pExtractJob, &ExtractJob::signalQuery, this, &BatchExtractJob::signalQuery);
            connect(pExtractJob, &ExtractJob::signalJobFinshed, this, &BatchExtractJob::slotHandleSingleJobFinished);
            addSubjob(pExtractJob);
        } else {
            qCDebug(appLog) << "Creating StepExtractJob for tar.7z archive";
            StepExtractJob *pStepExtractJob = new StepExtractJob(fileInfo.absoluteFilePath(), stOptions);
            connect(pStepExtractJob, &StepExtractJob::signalprogress, this, &BatchExtractJob::slotHandleSingleJobProgress);
            connect(pStepExtractJob, &StepExtractJob::signalCurFileName, this, &BatchExtractJob::slotHandleSingleJobCurFileName);
            connect(pStepExtractJob, &StepExtractJob::signalQuery, this, &BatchExtractJob::signalQuery);
            connect(pStepExtractJob, &StepExtractJob::signalJobFinshed, this, &BatchExtractJob::slotHandleSingleJobFinished);
            addSubjob(pStepExtractJob);
        }
        qCDebug(appLog) << "Extract item added successfully";
        return true;
    }

    qCWarning(appLog) << "Failed to create interface for extract item";
    return false;
}

void BatchExtractJob::slotHandleSingleJobProgress(double dPercentage)
{
    QFileInfo fileInfo(m_listFiles[m_iCurArchiveIndex]);
    qint64 qCurSize = fileInfo.size();      // 当前解压的压缩包大小
    double dProgress = double(qCurSize) * dPercentage /  m_qBatchTotalSize + m_dLastPercentage;
    qCDebug(appLog) << "Batch job progress:" << dProgress << "%, current file:" << fileInfo.fileName();
    emit signalprogress(dProgress);
}

void BatchExtractJob::slotHandleSingleJobCurFileName(const QString &strName)
{
    qCDebug(appLog) << "Current file being processed:" << strName;
    emit signalCurFileName(strName);
}

void BatchExtractJob::slotHandleSingleJobFinished()
{
    qCDebug(appLog) << "Single job finished handler called";
    if (m_pCurJob != nullptr) {
        qCDebug(appLog) << "Single job finished - Type:" << m_pCurJob->m_eJobType
                << "Result:" << m_pCurJob->m_eFinishedType;

        if (PFT_Error == m_pCurJob->m_eFinishedType || PFT_Cancel == m_pCurJob->m_eFinishedType) {
            // 获取结束结果
            m_eJobType = m_pCurJob->m_eJobType;
            m_eFinishedType = m_pCurJob->m_eFinishedType;
            m_eErrorType = m_pCurJob->m_eErrorType;

            qCWarning(appLog) << "Job failed or cancelled - ErrorType:" << m_eErrorType;
            // 子job错误或取消，发送结束信号
            emit signalJobFinshed();
            return;
        }

        // 移除当前job
        qCDebug(appLog) << "Removing completed subjob";
        removeSubjob(m_pCurJob);

        if (!hasSubjobs()) {
            qCDebug(appLog) << "All subjobs completed";
            // 若没有子job，发送结束信号
            emit signalJobFinshed();
        } else {
            ++m_iCurArchiveIndex;
            QFileInfo curFileInfo(m_listFiles[m_iCurArchiveIndex]);

            qCDebug(appLog) << "Starting next subjob for:" << curFileInfo.fileName();
            // 还存在子job，执行子job操作

            m_dLastPercentage += double(curFileInfo.size()) / m_qBatchTotalSize * 100;
            emit signalCurArchiveName(curFileInfo.fileName());
            m_pCurJob = subjobs().at(0);
            m_pCurJob->start();
        }
    } else {
        qCWarning(appLog) << "No current job to handle";
    }
}

BatchCreateJob::BatchCreateJob(QObject *parent)
    : BatchJob(parent)
{
    qCDebug(appLog) << "BatchCreateJob instance created";
    m_eJobType = JT_BatchCreate;
}

BatchCreateJob::~BatchCreateJob()
{
    // clearSubjobs() 由 ~BatchJob() 调用
}

void BatchCreateJob::setCompressOptions(const CompressOptions &options)
{
    m_stOptions = options;
}

void BatchCreateJob::setBatchTotalSize(qint64 qTotalSize)
{
    m_qBatchTotalSize = qTotalSize;
}

void BatchCreateJob::setMapItemSizes(const QMap<QString, qint64> &mapSizes)
{
    m_mapItemSizes = mapSizes;
}

void BatchCreateJob::setPreCalcFailures(const QStringList &listFailedItems,
                                        const QStringList &listFailedReasons)
{
    m_listFailedItems << listFailedItems;
    m_listFailedReasons << listFailedReasons;
    m_iFailedCount += listFailedItems.size();
}

void BatchCreateJob::setDisplayNames(const QStringList &listDisplayNames)
{
    m_listDisplayNames = listDisplayNames;
}

void BatchCreateJob::setOverwriteTargets(const QStringList &listTargets)
{
    m_setOverwriteTargets.clear();
    for (const QString &strTarget : listTargets) {
        m_setOverwriteTargets.insert(strTarget);
    }
}

QStringList BatchCreateJob::existingTargetFiles(const QString &strTargetPath, bool bSplit)
{
    QStringList listResult;
    if (strTargetPath.isEmpty()) {
        return listResult;
    }
    const QFileInfo targetInfo(strTargetPath);
    const QString strTargetAbs = targetInfo.absoluteFilePath();
    if (QFileInfo::exists(strTargetAbs)) {
        listResult << strTargetAbs;
    }
    if (!bSplit) {
        return listResult;
    }

    const QDir targetDir(targetInfo.absolutePath());
    const QFileInfoList listEntries = targetDir.entryInfoList(
                QDir::Files | QDir::Hidden | QDir::System, QDir::Name);
    const QString strPrefix = targetInfo.fileName() + ".";
    for (const QFileInfo &info : listEntries) {
        const QString strName = info.fileName();
        if (!strName.startsWith(strPrefix)) {
            continue;
        }
        const QString strDigits = strName.mid(strPrefix.length());
        if (strDigits.size() != 3) {
            continue;
        }
        bool bOk = false;
        const int iVolumeIndex = strDigits.toInt(&bOk);
        if (!bOk || iVolumeIndex < 1 || iVolumeIndex > 200) {
            continue;
        }
        const QString strAbsPath = info.absoluteFilePath();
        if (!listResult.contains(strAbsPath)) {
            listResult << strAbsPath;
        }
    }
    return listResult;
}

bool BatchCreateJob::setArchiveFiles(const QStringList &listFiles,
                                     const QStringList &listTargetPaths,
                                     UiTools::AssignPluginType eType)
{
    qCDebug(appLog) << "Setting archive files for batch create, count:" << listFiles.count();
    if (listFiles.isEmpty() || listFiles.count() != listTargetPaths.count()) {
        qCWarning(appLog) << "Invalid batch file/target list, files:" << listFiles.count()
                          << "targets:" << listTargetPaths.count();
        return false;
    }

    for (int i = 0; i < listFiles.count(); ++i) {
        const QString strDisplayName = m_listDisplayNames.value(i, listFiles.at(i));
        m_mapDisplayNames.insert(listFiles.at(i), strDisplayName);
        if (!addCreateItem(listFiles[i], listTargetPaths[i], eType)) {
            m_iFailedCount++;
            m_listFailedItems << strDisplayName;
            m_listFailedReasons << tr("Failed");
            const qint64 qFailedSize = m_mapItemSizes.value(listFiles.at(i), 0);
            m_qBatchTotalSize = qMax<qint64>(0, m_qBatchTotalSize - qFailedSize);
        }
    }
    return true;
}

bool BatchCreateJob::addCreateItem(const QString &strSourceFile,
                                   const QString &strTargetPath,
                                   UiTools::AssignPluginType eType)
{
    qCDebug(appLog) << "Adding create item for:" << strSourceFile << "->" << strTargetPath;
    // 待覆盖目标在启动前才删除，创建接口时按扩展名选择插件，避免旧文件内容影响 MIME 识别
    ReadOnlyArchiveInterface *pIface = m_setOverwriteTargets.contains(strTargetPath)
            ? UiTools::createWriteInterfaceByExtension(strTargetPath, eType)
            : UiTools::createInterface(strTargetPath, true, eType);
    if (!pIface) {
        qCWarning(appLog) << "Failed to create interface for:" << strTargetPath;
        return false;
    }

    FileEntry entry;
    QFileInfo srcInfo(strSourceFile);
    entry.strFullPath = strSourceFile;
    entry.strFileName = srcInfo.fileName();
    entry.isDirectory = srcInfo.isDir();
    entry.qSize = m_mapItemSizes.value(strSourceFile, srcInfo.size());
    QList<FileEntry> listEntry;
    listEntry << entry;

    CompressOptions stOptions = m_stOptions;
    stOptions.qTotalSize = entry.qSize;

    CreateJob *pCreateJob = new CreateJob(listEntry, pIface, stOptions, this);
    connect(pCreateJob, &CreateJob::signalprogress, this, &BatchCreateJob::slotHandleSingleJobProgress);
    connect(pCreateJob, &CreateJob::signalCurFileName, this, &BatchCreateJob::slotHandleSingleJobCurFileName);
    connect(pCreateJob, &CreateJob::signalJobFinshed, this, &BatchCreateJob::slotHandleSingleJobFinished);
    connect(pCreateJob, &CreateJob::signalQuery, this, &BatchCreateJob::signalQuery);

    pIface->setParent(pCreateJob);

    addSubjob(pCreateJob);
    m_listFiles << strSourceFile;
    m_listTargetPaths << strTargetPath;
    return true;
}

bool BatchCreateJob::removeCurrentOverwriteTarget()
{
    if (m_iCurArchiveIndex >= m_listTargetPaths.size()) {
        return true;
    }
    const QString strTargetPath = m_listTargetPaths.at(m_iCurArchiveIndex);
    if (!m_setOverwriteTargets.contains(strTargetPath)) {
        return true;
    }
    const QStringList listExisting = existingTargetFiles(strTargetPath, m_stOptions.bSplit);
    for (const QString &strExisting : listExisting) {
        if (QFileInfo(strExisting).isDir() || !QFile::remove(strExisting)) {
            qCWarning(appLog) << "Failed to remove existing target before batch compress:" << strExisting;
            return false;
        }
    }
    return true;
}

void BatchCreateJob::advanceAfterItem(const QString &strCurFile)
{
    if (m_qBatchTotalSize > 0) {
        const qint64 qCompletedSize = m_mapItemSizes.value(strCurFile, QFileInfo(strCurFile).size());
        m_dLastPercentage = qMin(100.0, m_dLastPercentage
                                 + double(qCompletedSize) / m_qBatchTotalSize * 100.0);
    }
    ++m_iCurArchiveIndex;
}

void BatchCreateJob::finishBatch()
{
    m_eJobType = JT_BatchCreate;
    if (m_iFailedCount == 0) {
        m_eFinishedType = PFT_Nomral;
        m_eErrorType = ET_NoError;
        emit signalprogress(100.0);
    } else {
        m_eFinishedType = PFT_Error;
        m_eErrorType = ET_PluginError;
    }
    emit signalBatchSummary(m_iSuccessCount, m_iFailedCount,
                            m_listFailedItems, m_listFailedReasons,
                            m_listSuccessPaths);
    emit signalJobFinshed();
}

bool BatchCreateJob::startNextJob()
{
    while (!subjobs().isEmpty() && m_iCurArchiveIndex < m_listFiles.size()) {
        m_pCurJob = subjobs().at(0);
        const QString strCurFile = m_listFiles.value(m_iCurArchiveIndex);
        if (!removeCurrentOverwriteTarget()) {
            ++m_iFailedCount;
            m_listFailedItems << displayNameFor(strCurFile);
            m_listFailedReasons << tr("Failed to replace the existing archive file");
            ArchiveJob *pFailedJob = m_pCurJob;
            m_pCurJob = nullptr;
            removeSubjobFromList(pFailedJob);
            pFailedJob->deleteLater();
            advanceAfterItem(strCurFile);
            continue;
        }
        emit signalCurArchiveName(QFileInfo(strCurFile).fileName());
        m_pCurJob->start();
        return true;
    }
    return false;
}

void BatchCreateJob::start()
{
    qCDebug(appLog) << "Starting batch create with" << subjobs().count() << "jobs";
    m_iCurArchiveIndex = 0;
    if (subjobs().count() == 0) {
        qCWarning(appLog) << "No subjobs to start";
        m_eFinishedType = PFT_Error;
        m_eErrorType = ET_PluginError;
        m_eJobType = JT_BatchCreate;
        emit signalBatchSummary(m_iSuccessCount, m_iFailedCount,
                                m_listFailedItems, m_listFailedReasons,
                                m_listSuccessPaths);
        emit signalJobFinshed();
        return;
    }
    if (!startNextJob()) {
        finishBatch();
    }
}

QString BatchCreateJob::outputPathForOpen(const QString &strTargetPath) const
{
    return m_stOptions.bSplit ? strTargetPath + QStringLiteral(".001") : strTargetPath;
}

void BatchCreateJob::cleanupCreatedTargetFiles(const QString &strTargetPath) const
{
    if (strTargetPath.isEmpty()) {
        return;
    }
    const QStringList listFiles = existingTargetFiles(strTargetPath, m_stOptions.bSplit);
    for (const QString &strPath : listFiles) {
        QFile::remove(strPath);
    }
    QFile::remove(strTargetPath);
}

QString BatchCreateJob::displayNameFor(const QString &strSourceFile) const
{
    return m_mapDisplayNames.value(strSourceFile, strSourceFile);
}

QString BatchCreateJob::failureReason(ErrorType eErrorType) const
{
    switch (eErrorType) {
    case ET_InsufficientDiskSpace:
        return tr("Insufficient disk space");
    case ET_LongNameError:
        return tr("File name too long");
    case ET_ExistVolume:
        return tr("The compressed volumes already exist");
    case ET_UserCancelOpertion:
        return tr("Canceled");
    default:
        return tr("Failed");
    }
}

bool BatchCreateJob::doKill()
{
    qCDebug(appLog) << "BatchCreateJob::doKill called";
    if (m_pCurJob) {
        m_pCurJob->kill();
    }
    return false;
}

void BatchCreateJob::slotHandleSingleJobProgress(double dPercentage)
{
    if (m_iCurArchiveIndex >= m_listFiles.size()) {
        emit signalprogress(qBound(0.0, dPercentage, 100.0));
        return;
    }
    if (m_qBatchTotalSize > 0) {
        const qint64 qCurSize = m_mapItemSizes.value(m_listFiles.value(m_iCurArchiveIndex), 0);
        const double dProgress = m_dLastPercentage
                + double(qCurSize) * dPercentage / m_qBatchTotalSize;
        emit signalprogress(qBound(0.0, dProgress, 100.0));
    } else if (!m_listFiles.isEmpty()) {
        const double dProgress = (double(m_iCurArchiveIndex) * 100.0 + dPercentage)
                / double(m_listFiles.size());
        emit signalprogress(qBound(0.0, dProgress, 100.0));
    } else {
        emit signalprogress(qBound(0.0, dPercentage, 100.0));
    }
}

void BatchCreateJob::slotHandleSingleJobCurFileName(const QString &strName)
{
    emit signalCurFileName(strName);
}

void BatchCreateJob::slotHandleSingleJobFinished()
{
    qCDebug(appLog) << "BatchCreateJob single job finished handler called";
    if (!m_pCurJob || (sender() && sender() != m_pCurJob)) {
        qCDebug(appLog) << "Ignore stale or duplicated batch finish notification";
        return;
    }

    const PluginFinishType eFinish = m_pCurJob->m_eFinishedType;
    const ErrorType eError = m_pCurJob->m_eErrorType;
    const QString strCurFile = m_listFiles.value(m_iCurArchiveIndex);
    const QString strCurTarget = m_listTargetPaths.value(m_iCurArchiveIndex);

    if (PFT_Nomral == eFinish) {
        ++m_iSuccessCount;
        m_listSuccessPaths << outputPathForOpen(strCurTarget);
    } else if (PFT_Error == eFinish) {
        ++m_iFailedCount;
        m_listFailedItems << displayNameFor(strCurFile);
        m_listFailedReasons << failureReason(eError);
        cleanupCreatedTargetFiles(strCurTarget);
    } else if (PFT_Cancel == eFinish) {
        cleanupCreatedTargetFiles(strCurTarget);
        ++m_iFailedCount;
        m_listFailedItems << displayNameFor(strCurFile);
        m_listFailedReasons << failureReason(ET_UserCancelOpertion);

        // 子 Job 的 kill() 已通过 finishJob() 调用 deleteLater()，仅从列表移除
        removeSubjobFromList(m_pCurJob);
        m_pCurJob = nullptr;

        m_eFinishedType = PFT_Cancel;
        m_eErrorType = ET_UserCancelOpertion;
        m_eJobType = JT_BatchCreate;
        emit signalBatchSummary(m_iSuccessCount, m_iFailedCount,
                                m_listFailedItems, m_listFailedReasons,
                                m_listSuccessPaths);
        emit signalJobFinshed();
        return;
    }

    ArchiveJob *pFinishedJob = m_pCurJob;
    removeSubjobFromList(pFinishedJob);
    m_pCurJob = nullptr;
    pFinishedJob->deleteLater();

    advanceAfterItem(strCurFile);

    if (!hasSubjobs()) {
        finishBatch();
    } else {
        QTimer::singleShot(0, this, &BatchCreateJob::launchNextJob);
    }
}

void BatchCreateJob::launchNextJob()
{
    if (!m_pCurJob && !subjobs().isEmpty() && m_iCurArchiveIndex < m_listFiles.size()) {
        if (!startNextJob()) {
            finishBatch();
        }
    }
}
