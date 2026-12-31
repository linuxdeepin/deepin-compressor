// Copyright (C) 2019 ~ 2020 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "datamodel.h"
#include "uistruct.h"
#include "mimetypedisplaymanager.h"
#include "mimetypes.h"
#include "uitools.h"
#include "common/ddlog.h"

#include <QDateTime>
#include <QDebug>
#include <QMimeDatabase>
#include <QIcon>
#include <QCollator>
#include <QElapsedTimer>
#include <QItemSelection>
#include <DGuiApplicationHelper>

#include <algorithm>
#include <numeric>

DGUI_USE_NAMESPACE

DataModel::DataModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    qCDebug(appLog) << "DataModel constructor called";
    m_pMimetype = new MimeTypeDisplayManager(this);
    qCDebug(appLog) << "DataModel initialized with MimeTypeDisplayManager";
}

DataModel::~DataModel()
{
    qCDebug(appLog) << "DataModel destructor called";

}

QVariant DataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    // qCDebug(appLog) << "Getting header data for section:" << section << "role:" << role;
    Q_UNUSED(orientation)

    if (Qt::DisplayRole == role) {
        return m_listColumn[section];           // 返回表头对应列的内容
    } else if (Qt::TextAlignmentRole == role) {
        return QVariant(Qt::AlignLeft | Qt::AlignVCenter);  // 表头左对齐
    }

    return QVariant();
}

QVariant DataModel::data(const QModelIndex &index, int role) const
{
    // qCDebug(appLog) << "Getting data for index:" << index << "role:" << role;
    if (!index.isValid()) {
        return QVariant();
    }

    int iRow = index.row();
    int iColumn = index.column();

    if (iRow < 0 || iRow >= m_listEntry.size()
            || iColumn < 0 || iColumn >= m_listColumn.size()) {
        return QVariant();
    }

    FileEntry entry = m_listEntry[iRow];

    // 文件类型     文件夹子文件数目/文件大小
    QString strSize;    // 显示大小（项）

    if (entry.isDirectory) {
        strSize = QString::number(entry.qSize) + " " + tr("item(s)");
    } else {
        strSize = UiTools::humanReadableSize(entry.qSize, 1);
    }

    switch (role) {
    // 显示数据
    case Qt::DisplayRole: {
        switch (iColumn) {
        case DC_Name: {
            if(entry.strAlias.isEmpty() || entry.strAlias.isNull()) {
                return entry.strFileName;
            } else {
                return entry.strAlias;
            }
        }
        case DC_Time: {
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
            return QDateTime::fromTime_t(entry.uLastModifiedTime).toString("yyyy/MM/dd hh:mm:ss");
#else
            return QDateTime::fromSecsSinceEpoch(entry.uLastModifiedTime).toString("yyyy/MM/dd hh:mm:ss");
#endif
        }
        case DC_Type: {
            CustomMimeType mimetype = determineMimeType(entry.strFullPath);  // 根据全路径获取类型
            return m_pMimetype->displayName(mimetype.name());
        }
        case DC_Size: {
            return strSize; // 第四列绑定大小（文件夹为子文件数目，文件为大小）
        }
        }
        break;
    }
    // 数据信息
    case Qt::UserRole: {
        return QVariant::fromValue(entry); // 每一列绑定FileEntry数据
    }
    // 图标数据
    case Qt::DecorationRole: {
        if (DC_Name == iColumn) {
            QMimeDatabase db;
            QIcon icon;
            // 根据类型获取文件类型图标
            entry.isDirectory ? icon = QIcon::fromTheme(db.mimeTypeForName(QStringLiteral("inode/directory")).iconName()).pixmap(24, 24)
                                       : icon = QIcon::fromTheme(db.mimeTypeForFile(entry.strFileName).iconName()).pixmap(24, 24);

            // 如果获取到的图标为空，则默认给一个名称为 "empty" 的图标
            if (icon.isNull()) {
                icon = QIcon::fromTheme("empty").pixmap(24, 24);
            }

#ifdef DTKWIDGET_CLASS_DSizeMode
            if (DGuiApplicationHelper::instance()->sizeMode() == DGuiApplicationHelper::NormalMode) {
                return icon;
            } else {
                return icon.pixmap(16, 16);
            }
#else
            return icon;
#endif
        }

        return QVariant();
    }
    }

    return QVariant();
}

int DataModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return m_listEntry.count();
}

int DataModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return m_listColumn.count();
}

void DataModel::refreshFileEntry(const QList<FileEntry> &listEntry)
{
    qCDebug(appLog) << "Refreshing file entries, count:" << listEntry.size();
    beginResetModel();
    m_listEntry = listEntry;
    endResetModel();
    qCDebug(appLog) << "File entries refreshed successfully";
}

QItemSelection DataModel::getSelectItem(const QStringList &listName)
{
    qCDebug(appLog) << "Getting selection for items:" << listName;
    QItemSelection selection;

    for (int i = 0; i < m_listEntry.size(); ++i) {
        QModelIndex index = this->index(i, DC_Name);
        // 处理是否需要选中的文件
        if (listName.contains(index.data(Qt::DisplayRole).toString())) {
            QModelIndex left = this->index(index.row(), DC_Name);
            QModelIndex right = this->index(index.row(), DC_Size);
            QItemSelection sel(left, right);
            selection.merge(sel, QItemSelectionModel::Select);  // 多选合并
        }
    }

    return selection;
}

QModelIndex DataModel::getListEntryIndex(const QString &listName)
{
    qCDebug(appLog) << "Getting index for entry:" << listName;
    for (int i = 0; i < m_listEntry.size(); ++i) {
        QModelIndex index = this->index(i, DC_Name);
        // 处理是否需要选中的文件
        if ((index.data(Qt::DisplayRole).toString()) == listName) {
            return index;
        }
    }

    return  QModelIndex();
}

void DataModel::sort(int column, Qt::SortOrder order)
{
    qCDebug(appLog) << "Sorting by column:" << column << "order:" << order;
    if (0 > column || 3 < column) {
        return;
    }

//    qCInfo(appLog) << "更新排序";

    // 类型和名称的比较开销较大（MIME 探测、QCollator 构造），在排序前统一准备，避免每次比较都重复计算
    const QList<FileEntry> listEntry = m_listEntry;
    QStringList listTypeName;
    if (DC_Type == column) {
        listTypeName.reserve(listEntry.size());
        for (const FileEntry &entry : listEntry) {
            listTypeName << m_pMimetype->displayName(determineMimeType(entry.strFullPath).name());
        }
    }

    QCollator sortCollator;
    if (DC_Name == column) {
        sortCollator.setNumericMode(true);  // 打开数字排序模式
        sortCollator.setCaseSensitivity(Qt::CaseInsensitive);
    }

    const bool bAscending = (Qt::AscendingOrder == order);
    QVector<int> listIndex(listEntry.size());
    std::iota(listIndex.begin(), listIndex.end(), 0);

    beginResetModel();//在开始添加此函数
    std::stable_sort(listIndex.begin(), listIndex.end(), [&](int iLeft, int iRight) -> bool {
        const FileEntry &entrya = listEntry.at(iLeft);
        const FileEntry &entryb = listEntry.at(iRight);

        //文件与目录分开排序,目录始终在前
        if (entrya.isDirectory != entryb.isDirectory) {
            return entrya.isDirectory;
        }

        switch (column)
        {
        case DC_Name: {
            // 对首字母是汉字进行额外处理
            if (!entrya.strFileName.isEmpty() && !entryb.strFileName.isEmpty()) {
                const bool bHana = (entrya.strFileName.at(0).script() == QChar::Script_Han);
                const bool bHanb = (entryb.strFileName.at(0).script() == QChar::Script_Han);
                if (bHana != bHanb) {
                    return bHana != bAscending;
                }
            }
            // 默认排序
            const int iResult = sortCollator.compare(entrya.strFileName, entryb.strFileName);
            return bAscending ? (iResult < 0) : (iResult > 0);
        }
        case DC_Time: {
            // 比较文件最后一次修改时间
            return bAscending ? (entrya.uLastModifiedTime < entryb.uLastModifiedTime)
                              : (entrya.uLastModifiedTime > entryb.uLastModifiedTime);
        }
        case DC_Type: {
            // 比较显示类型
            const int iResult = sortCollator.compare(listTypeName.at(iLeft), listTypeName.at(iRight));
            return bAscending ? (iResult < 0) : (iResult > 0);
        }
        case DC_Size: {
            return bAscending ? (entrya.qSize < entryb.qSize) : (entrya.qSize > entryb.qSize);
        }
        default:
            return false;
        }
    });

    for (int i = 0; i < listIndex.size(); ++i) {
        m_listEntry[i] = listEntry.at(listIndex.at(i));
    }

    endResetModel();  //在结束前添加此函数
}
