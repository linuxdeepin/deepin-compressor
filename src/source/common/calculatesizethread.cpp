// Copyright (C) 2019-2026 ~ 2026 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "calculatesizethread.h"
#include <QDebug>
#include "common/ddlog.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QDirIterator>
#include <QMutex>
#include <QSet>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrent>

static QMutex mutex; // 静态全局变量只在定义该变量的源文件内有效

CalculateSizeThread::CalculateSizeThread(const QStringList &listfiles, const QString &strArchiveFullPath, const QList<FileEntry> &listAddEntry, const CompressOptions &stOptions, QObject *parent)
    : QThread(parent)
    , m_files(listfiles)
    , m_strArchiveFullPath(strArchiveFullPath)
    , m_listAddEntry(listAddEntry)
    , m_stOptions(stOptions)
{
    qCDebug(appLog) << "CalculateSizeThread initialized with" << listfiles.size() << "files to process";
    qRegisterMetaType<QList<FileEntry>>("QList<FileEntry>");
    qRegisterMetaType<CompressOptions>("CompressOptions");
    qRegisterMetaType<QMap<QString, qint64>>("QMap<QString,qint64>");
}

void CalculateSizeThread::set_thread_stop(bool thread_stop)
{
    qCInfo(appLog) << "set_thread_stop:" << thread_stop;
    m_thread_stop = thread_stop;
}

void CalculateSizeThread::run()
{
    qCDebug(appLog) << "CalculateSizeThread::run() started";
    QElapsedTimer time1;
    time1.start();
    foreach (QString file, m_files) {
        if (m_thread_stop) {
            qCDebug(appLog) << "CalculateSizeThread stopped by request";
            return;
        }

        QFileInfo fileInfo(file);

        FileEntry entry;
        entry.strFullPath = fileInfo.filePath();    // 文件全路径
        entry.strFileName = fileInfo.fileName();    // 文件名
        entry.isDirectory = fileInfo.isDir() && !fileInfo.isSymLink();   // 是否是文件夹
        entry.qSize = fileInfo.isSymLink() ? 0 : fileInfo.size();   // 大小（符号链接不跟随目标）
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        entry.uLastModifiedTime = fileInfo.lastModified().toTime_t();   // 最后一次修改时间
#else
        entry.uLastModifiedTime = fileInfo.lastModified().toSecsSinceEpoch();   // 最后一次修改时间
#endif

        // 待压缩文件已经不存在
        if (!fileInfo.exists()) {
            qCWarning(appLog) << "File not exists:" << fileInfo.absoluteFilePath();
            if (m_bBatchMode) {
                mutex.lock();
                m_listFailedItems << fileInfo.absoluteFilePath();
                if (fileInfo.isSymLink()) {
                    m_listFailedReasons << tr("The original file of %1 does not exist, please check and try again").arg(fileInfo.absoluteFilePath());
                } else {
                    m_listFailedReasons << tr("%1 does not exist on the disk, please check and try again").arg(fileInfo.absoluteFilePath());
                }
                mutex.unlock();
                continue;
            } else {
                if (fileInfo.isSymLink()) {
                    emit signalError(tr("The original file of %1 does not exist, please check and try again").arg(fileInfo.absoluteFilePath()), fileInfo.absoluteFilePath());
                } else {
                    emit signalError(tr("%1 does not exist on the disk, please check and try again").arg(fileInfo.absoluteFilePath()), fileInfo.absoluteFilePath());
                }
                set_thread_stop(true);
                return;
            }
        }

        // 待压缩文件不可读
        if (!fileInfo.isReadable()) {
            qCWarning(appLog) << "File not readable:" << fileInfo.absoluteFilePath();
            if (m_bBatchMode) {
                mutex.lock();
                m_listFailedItems << fileInfo.absoluteFilePath();
                m_listFailedReasons << tr("You do not have permission to compress %1").arg(fileInfo.absoluteFilePath());
                mutex.unlock();
                continue;
            } else {
                emit signalError(tr("You do not have permission to compress %1").arg(fileInfo.absoluteFilePath()), fileInfo.absoluteFilePath());
                set_thread_stop(true);
                return;
            }
        }

        bool bIsBatchDirectory = entry.isDirectory;
        if (m_bBatchMode) {
            // 批量模式下符号链接目录不做递归遍历，按普通条目统计，避免越出所选根目录
            bIsBatchDirectory = entry.isDirectory && !fileInfo.isSymLink();
        }
        if (!bIsBatchDirectory) {  // 如果为文件，直接获取大小
            mutex.lock();
            m_qTotalSize += entry.qSize;
            m_listAllEntry << entry;
            if (m_bBatchMode) {
                m_mapItemSizes[file] = entry.qSize;
            }
            mutex.unlock();
        } else {    // 如果是文件夹，递归获取所有子文件大小总和
            if (m_bBatchMode) {
                // 批量模式以顶层项为单位单次遍历，预览与递归统计使用同一套语义
                qint64 qDirSize = 0;
                QList<FileEntry> listDirEntries;
                QString strFailedReason;
                QSet<QString> setVisitedDirs;
                const bool bCollected = collectBatchDirectory(file, file, qDirSize,
                                                              listDirEntries, strFailedReason,
                                                              setVisitedDirs);
                if (m_thread_stop) {
                    return;
                }
                if (!bCollected) {
                    mutex.lock();
                    m_listFailedItems << fileInfo.absoluteFilePath();
                    m_listFailedReasons << (strFailedReason.isEmpty()
                                            ? tr("Failed")
                                            : strFailedReason);
                    mutex.unlock();
                    continue;
                }

                mutex.lock();
                m_qTotalSize += qDirSize;
                m_mapItemSizes[file] = qDirSize;
                m_listAllEntry << entry;
                m_listAllEntry << listDirEntries;
                mutex.unlock();
            } else {
                mutex.lock();
                m_listAllEntry << entry;
                mutex.unlock();
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
                QtConcurrent::run(this, &CalculateSizeThread::ConstructAddOptionsByThread, file);
#else
                QtConcurrent::run([this, file]() {
                    ConstructAddOptionsByThread(file);
                });
#endif
            }
        }
    }

    // 等待线程池结束
    QThreadPool::globalInstance()->waitForDone();
    if (m_thread_stop) {
        qCDebug(appLog) << "CalculateSizeThread stopped before completion";
        return;
    }

    m_stOptions.qTotalSize = m_qTotalSize;
    emit signalFinishCalculateSize(m_qTotalSize, m_strArchiveFullPath, m_listAddEntry, m_stOptions, m_listAllEntry,
                                  m_mapItemSizes, m_listFailedItems, m_listFailedReasons);
    qCInfo(appLog) << QString("计算大小线程结束，耗时:%1ms，文件总大小:%2B").arg(time1.elapsed()).arg(m_qTotalSize);
}

bool CalculateSizeThread::collectBatchDirectory(const QString &path,
                                                 const QString &rootItem,
                                                 qint64 &qDirSize,
                                                 QList<FileEntry> &listEntries,
                                                 QString &strFailedReason,
                                                 QSet<QString> &setVisitedDirs)
{
    if (m_thread_stop) {
        return false;
    }
    const QFileInfo dirInfo(path);
    if (!dirInfo.exists()) {
        if (dirInfo.isSymLink()) {
            strFailedReason = tr("The original file of %1 does not exist, please check and try again")
                    .arg(dirInfo.absoluteFilePath());
        } else {
            strFailedReason = tr("%1 does not exist on the disk, please check and try again")
                    .arg(dirInfo.absoluteFilePath());
        }
        return false;
    }
    if (!dirInfo.isReadable()) {
        strFailedReason = tr("You do not have permission to compress %1")
                .arg(dirInfo.absoluteFilePath());
        return false;
    }
    const QString strRootCanonical = QFileInfo(rootItem).canonicalFilePath();
    const QString strCanonical = dirInfo.canonicalFilePath();
    if (!strCanonical.isEmpty()) {
        if (setVisitedDirs.contains(strCanonical)) {
            return true;
        }
        setVisitedDirs.insert(strCanonical);
    }

    const QDir dir(path);
    const QFileInfoList list = dir.entryInfoList(QDir::AllEntries | QDir::System
                                                 | QDir::NoDotAndDotDot | QDir::Hidden);
    for (const QFileInfo &childInfo : list) {
        if (m_thread_stop) {
            return false;
        }
        FileEntry childEntry;
        childEntry.strFullPath = childInfo.filePath();
        childEntry.strFileName = childInfo.fileName();
        // 符号链接目录不递归，按普通条目处理
        childEntry.isDirectory = childInfo.isDir() && !childInfo.isSymLink();
        childEntry.qSize = childInfo.isSymLink() ? 0 : childInfo.size();
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        childEntry.uLastModifiedTime = childInfo.lastModified().toTime_t();
#else
        childEntry.uLastModifiedTime = childInfo.lastModified().toSecsSinceEpoch();
#endif
        if (!childInfo.exists()) {
            if (childInfo.isSymLink()) {
                strFailedReason = tr("The original file of %1 does not exist, please check and try again")
                        .arg(childInfo.absoluteFilePath());
            } else {
                strFailedReason = tr("%1 does not exist on the disk, please check and try again")
                        .arg(childInfo.absoluteFilePath());
            }
            return false;
        }
        if (!childInfo.isReadable()) {
            strFailedReason = tr("You do not have permission to compress %1")
                    .arg(childInfo.absoluteFilePath());
            return false;
        }
        if (childEntry.isDirectory) {
            const QString strChildCanonical = childInfo.canonicalFilePath();
            const QString strRootPrefix = strRootCanonical.endsWith(QDir::separator())
                    ? strRootCanonical
                    : strRootCanonical + QDir::separator();
            if (!strRootCanonical.isEmpty() && !strChildCanonical.isEmpty()
                    && !strChildCanonical.startsWith(strRootPrefix)) {
                // 越出所选根目录的目录不纳入递归
                continue;
            }
            listEntries << childEntry;
            if (!collectBatchDirectory(childEntry.strFullPath, rootItem, qDirSize,
                                       listEntries, strFailedReason, setVisitedDirs)) {
                return false;
            }
        } else {
            qDirSize += childEntry.qSize;
            listEntries << childEntry;
        }
    }
    return true;
}

void CalculateSizeThread::ConstructAddOptionsByThread(const QString &path)
{
    qCDebug(appLog) << "Processing directory:" << path;
    QDir dir(path);
    if (!dir.exists()) {
        qCWarning(appLog) << "Directory not exists:" << path;
        return;
    }
    // 获得文件夹中的文件列表
    QFileInfoList list = dir.entryInfoList(QDir::AllEntries | QDir::System
                                           | QDir::NoDotAndDotDot | QDir::Hidden);

    for (int i = 0; i < list.count(); ++i) {
        if (m_thread_stop) {
            return;
        }

        QFileInfo fileInfo = list.at(i);

        FileEntry entry;
        entry.strFullPath = fileInfo.filePath();    // 文件全路径
        entry.strFileName = fileInfo.fileName();    // 文件名
        entry.isDirectory = fileInfo.isDir();   // 是否是文件夹
        entry.qSize = fileInfo.size();   // 大小
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        entry.uLastModifiedTime = fileInfo.lastModified().toTime_t();   // 最后一次修改时间
#else   
        entry.uLastModifiedTime = fileInfo.lastModified().toSecsSinceEpoch();   // 最后一次修改时间
#endif

        // 待压缩文件已经不存在
        if (!fileInfo.exists()) {
            qCWarning(appLog) << "File not exists in directory:" << fileInfo.absoluteFilePath();
            if (m_bBatchMode) {
                // 批量模式：记录失败项，跳过继续
                mutex.lock();
                m_listFailedItems << fileInfo.absoluteFilePath();
                if (fileInfo.isSymLink()) {
                    m_listFailedReasons << tr("The original file of %1 does not exist, please check and try again").arg(fileInfo.absoluteFilePath());
                } else {
                    m_listFailedReasons << tr("%1 does not exist on the disk, please check and try again").arg(fileInfo.absoluteFilePath());
                }
                mutex.unlock();
                continue;
            }
            if (fileInfo.isSymLink()) {
                qCInfo(appLog) << "*********" << fileInfo.filePath();
                emit signalError(tr("The original file of %1 does not exist, please check and try again").arg(fileInfo.absoluteFilePath()), fileInfo.absoluteFilePath());
            } else {
                emit signalError(tr("%1 does not exist on the disk, please check and try again").arg(fileInfo.absoluteFilePath()), fileInfo.absoluteFilePath());
            }

            set_thread_stop(true);
            return;
        }

        // 待压缩文件不可读
        if (!fileInfo.isReadable()) {
            qCWarning(appLog) << "File not readable in directory:" << fileInfo.absoluteFilePath();
            if (m_bBatchMode) {
                // 批量模式：记录失败项，跳过继续
                mutex.lock();
                m_listFailedItems << fileInfo.absoluteFilePath();
                m_listFailedReasons << tr("You do not have permission to compress %1").arg(fileInfo.absoluteFilePath());
                mutex.unlock();
                continue;
            }
            emit signalError(tr("You do not have permission to compress %1").arg(fileInfo.absoluteFilePath()), fileInfo.absoluteFilePath());

            set_thread_stop(true);
            return;
        }

        if (entry.isDirectory) {
            mutex.lock();
            m_listAllEntry << entry;
            mutex.unlock();
            // 如果是文件夹 则将此文件夹放入线程池中进行计算
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            QtConcurrent::run(this, &CalculateSizeThread::ConstructAddOptionsByThread, entry.strFullPath);
#else
            QtConcurrent::run([this, entry]() {
                ConstructAddOptionsByThread(entry.strFullPath);
            });
#endif
        } else {
            mutex.lock();
            // 如果是文件则直接计算大小
            m_qTotalSize += entry.qSize;
            m_listAllEntry << entry;
            mutex.unlock();
        }
    }
}
