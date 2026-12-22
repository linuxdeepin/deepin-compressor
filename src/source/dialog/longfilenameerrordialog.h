// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LONGFILENAMEERRORDIALOG_H
#define LONGFILENAMEERRORDIALOG_H

#include <DDialog>
#include <DLabel>

DWIDGET_USE_NAMESPACE

/**
 * @brief The LongFileNameErrorDialog class
 *        超长文件名/超长目录层级受限错误对话框
 */
class LongFileNameErrorDialog : public DDialog
{
    Q_OBJECT

public:
    enum Scenario {
        ScenarioA_ULnfsOff = 0,              // ulnfs 未开启，显示「开启长文件名支持」按钮
        ScenarioB_ULnfsOnNotRestarted,       // ulnfs 已开启但未重启生效，提示需重启
        ScenarioC_TargetOnFat32,             // 目标在 FAT32 等不支持长文件名的分区
        ScenarioD_TargetOnOtherMount         // ulnfs 已开启但目标在额外挂载盘等非默认支持目录
    };

    explicit LongFileNameErrorDialog(const QString &fileName, const QString &targetPath, QWidget *parent = nullptr, int fileCount = 1);
    ~LongFileNameErrorDialog() override;

    int showDialog();

    Scenario currentScenario() const;
    bool isUlfsEnabled() const;
    bool isTargetOnLnfs() const;
    bool isTargetInDefaults() const;
    bool isTargetOnFat32() const;
    QStringList getUlfsDefaults() const;

private:
    void setupUI();
    void enableUlfsAndAddDefaults();
    int showRestartDialog();
    bool requestReboot();

    QString m_fileName;
    QString m_targetPath;
    Scenario m_scenario;
    int m_fileCount;
    int m_enableBtnIndex;
    int m_addToDefaultsBtnIndex;
};

#endif // LONGFILENAMEERRORDIALOG_H
