// Copyright (C) 2019 ~ 2026 Uniontech Software Technology Co.,Ltd.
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
        entry.isDirectory = fileInfo.isDir();   // 是否是文件夹
        entry.qSize = fileInfo.size();   // 大小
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

        if (!entry.isDirectory) {  // 如果为文件，直接获取大小
            mutex.lock();
            m_qTotalSize += entry.qSize;
            m_listAllEntry << entry;
            if (m_bBatchMode) {
                m_mapItemSizes[file] = entry.qSize;
            }
            mutex.unlock();
        } else {    // 如果是文件夹，递归获取所有子文件大小总和
            if (m_bBatchMode) {
                // 批量模式以顶层项为单位：目录内任意必需子项不可用时，整个目录项记为失败并跳过
                qint64 dirTotalSize = 0;
                QString strFailedReason;
                QDirIterator dirIt(file, QDir::AllEntries | QDir::Hidden | QDir::System
                                   | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
                while (dirIt.hasNext()) {
                    dirIt.next();
                    const QFileInfo childInfo = dirIt.fileInfo();
                    if (!childInfo.exists()) {
                        if (childInfo.isSymLink()) {
                            strFailedReason = tr("The original file of %1 does not exist, please check and try again")
                                    .arg(childInfo.absoluteFilePath());
                        } else {
                            strFailedReason = tr("%1 does not exist on the disk, please check and try again")
                                    .arg(childInfo.absoluteFilePath());
                        }
                        break;
                    }
                    if (!childInfo.isReadable()) {
                        strFailedReason = tr("You do not have permission to compress %1")
                                .arg(childInfo.absoluteFilePath());
                        break;
                    }
                    if (!childInfo.isDir()) {
                        dirTotalSize += childInfo.size();
                    }
                }
                if (!strFailedReason.isEmpty()) {
                    mutex.lock();
                    m_listFailedItems << fileInfo.absoluteFilePath();
                    m_listFailedReasons << strFailedReason;
                    mutex.unlock();
                    continue;
                }

                mutex.lock();
                m_mapItemSizes[file] = dirTotalSize;
                // 不在此处累加 m_qTotalSize：子文件大小由 ConstructAddOptionsByThread 递归累加，
                // 此处再累加会导致文件夹大小被重复计算
                m_listAllEntry << entry;
                mutex.unlock();
            } else {
                mutex.lock();
                m_listAllEntry << entry;
                mutex.unlock();
            }
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            QtConcurrent::run(this, &CalculateSizeThread::ConstructAddOptionsByThread, file);
#else
            QtConcurrent::run([this, file]() {
                ConstructAddOptionsByThread(file);
            });
#endif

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
