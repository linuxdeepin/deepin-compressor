// Copyright (C) 2019-2026 ~ 2026 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2022-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "popupdialog.h"
#include "uitools.h"
#include "queries.h"
#include "common/ddlog.h"

#include <DWidget>
#include <DFontSizeManager>
#include <DCheckBox>
#include <DRadioButton>
#include <QEvent>
#include <QFontMetrics>
#include <QVBoxLayout>
#include <QDebug>
#include <DPasswordEdit>
#include <QFileInfo>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QRegularExpressionValidator>
#else
#include <QRegExpValidator>
#endif
const int g_nTextLength = 255;
const int g_nDlgWidth = 380;
const int g_nDlgHeight = 178;
const int g_nLableHeight = 20;
const int g_nLineEditHeight = 36;

TipDialog::TipDialog(QWidget *parent)
    : DDialog(parent)
{
    qCDebug(appLog) << "TipDialog constructor";
    setFixedWidth(380);
    // 设置对话框图标
    QPixmap pixmap = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_warning_32px.svg", QSize(32, 32));
    setIcon(pixmap);
    qCDebug(appLog) << "TipDialog initialized with icon";
}

TipDialog::~TipDialog()
{
    qCDebug(appLog) << "TipDialog destroyed";
}

int TipDialog::showDialog(const QString &strDesText, const QString btnMsg, ButtonType btnType, const QString &strToolTip)
{
    qCDebug(appLog) << "Showing TipDialog with message:" << strDesText;
    m_strDesText = strDesText;
    // 描述内容
    DLabel *pDesLbl = new DLabel(this);
    pDesLbl->setObjectName("ContentLabel");
    pDesLbl->setFixedWidth(340);
    pDesLbl->setForegroundRole(DPalette::ToolTipText);
    DFontSizeManager::instance()->bind(pDesLbl, DFontSizeManager::T6, QFont::Medium);
    pDesLbl->setText(strDesText);
    pDesLbl->setAlignment(Qt::AlignCenter);
    // 设置提示信息
    if (!strToolTip.isEmpty())
        pDesLbl->setToolTip(strToolTip);

    // 确定按钮
    addButton(btnMsg, true, btnType);
    addContent(pDesLbl, Qt::AlignHCenter); // 使用Qt::AlignHCenter效果最好

    autoFeed(pDesLbl);

    return exec();
}

void TipDialog::autoFeed(DLabel *label)
{
    qCDebug(appLog) << "Auto-feeding text for TipDialog";
    NewStr newstr = autoCutText(m_strDesText, label);
    label->setText(newstr.resultStr);
    int height_lable = newstr.strList.size() * newstr.fontHeifht;
    label->setMinimumHeight(height_lable);
    if (0 == m_iLabelOldHeight) { // 第一次exec自动调整
        qCDebug(appLog) << "First time adjusting size";
        adjustSize();
    } else {
        qCDebug(appLog) << "Adjusting height based on font change";
        setMinimumHeight(m_iDialogOldHeight - m_iLabelOldHeight + height_lable); //字号变化后自适应调整
    }
    m_iLabelOldHeight = height_lable;
    m_iDialogOldHeight = height();
    qCDebug(appLog) << "TipDialog auto-feed completed, new height:" << height();
}

void TipDialog::changeEvent(QEvent *event)
{
    if (QEvent::FontChange == event->type()) {
        qCDebug(appLog) << "TipDialog font change event detected";
        Dtk::Widget::DLabel *p = findChild<Dtk::Widget::DLabel *>("ContentLabel");
        if (nullptr != p) {
            qCDebug(appLog) << "Updating TipDialog layout for font change";
            autoFeed(p);
        }
    }
    DDialog::changeEvent(event);
}

SimpleQueryDialog::SimpleQueryDialog(QWidget *parent)
    : DDialog(parent)
{
    qCDebug(appLog) << "SimpleQueryDialog constructor";
    setFixedWidth(380);

    // 设置对话框图标
    QPixmap pixmap = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_warning_32px.svg", QSize(32, 32));
    setIcon(pixmap);
    qCDebug(appLog) << "SimpleQueryDialog initialized with icon";
}

SimpleQueryDialog::~SimpleQueryDialog()
{
    qCDebug(appLog) << "SimpleQueryDialog destroyed";
}

int SimpleQueryDialog::showDialog(const QString &strDesText, const QString btnMsg1, DDialog::ButtonType btnType1, const QString btnMsg2, DDialog::ButtonType btnType2, const QString btnMsg3, DDialog::ButtonType btnType3)
{
    qCDebug(appLog) << "Showing SimpleQueryDialog with message:" << strDesText;
    m_strDesText = strDesText;
    // 描述内容
    DLabel *pDesLbl = new DLabel(this);
    pDesLbl->setObjectName("ContentLabel");
    pDesLbl->setFixedWidth(340);
    pDesLbl->setForegroundRole(DPalette::ToolTipText);
    DFontSizeManager::instance()->bind(pDesLbl, DFontSizeManager::T6, QFont::Medium);
    pDesLbl->setText(strDesText);
    pDesLbl->setAlignment(Qt::AlignCenter);

    // 确定按钮
    addButton(btnMsg1, true, btnType1);
    addButton(btnMsg2, true, btnType2);
    if (btnMsg3.size() > 0) {
        addButton(btnMsg3, true, btnType3);
    }

    addContent(pDesLbl, Qt::AlignHCenter);

    autoFeed(pDesLbl);

    return exec();
}

void SimpleQueryDialog::autoFeed(DLabel *label)
{
    qCDebug(appLog) << "Auto-feeding text for SimpleQueryDialog";
    NewStr newstr = autoCutText(m_strDesText, label);
    label->setText(newstr.resultStr);
    int height_lable = newstr.strList.size() * newstr.fontHeifht;
    label->setMinimumHeight(height_lable);
    if (0 == m_iLabelOldHeight) { // 第一次exec自动调整
        qCDebug(appLog) << "First time adjusting size";
        adjustSize();
    } else {
        qCDebug(appLog) << "Adjusting height based on font change";
        setMinimumHeight(m_iDialogOldHeight - m_iLabelOldHeight + height_lable); //字号变化后自适应调整
    }
    m_iLabelOldHeight = height_lable;
    m_iDialogOldHeight = height();
    qCDebug(appLog) << "SimpleQueryDialog auto-feed completed, new height:" << height();
}

void SimpleQueryDialog::changeEvent(QEvent *event)
{
    if (QEvent::FontChange == event->type()) {
        qCDebug(appLog) << "SimpleQueryDialog font change event detected";
        Dtk::Widget::DLabel *p = findChild<Dtk::Widget::DLabel *>("ContentLabel");
        if (nullptr != p) {
            qCDebug(appLog) << "Updating SimpleQueryDialog layout for font change";
            autoFeed(p);
        }
    }

    DDialog::changeEvent(event);
}

OverwriteQueryDialog::OverwriteQueryDialog(QWidget *parent)
    : DDialog(parent)
{
    qCDebug(appLog) << "OverwriteQueryDialog constructor";
    setFixedWidth(380);
    // 设置对话框图标
    QPixmap pixmap = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_warning_32px.svg", QSize(64, 64));
    setIcon(pixmap);
    qCDebug(appLog) << "OverwriteQueryDialog initialized with icon";
}

OverwriteQueryDialog::~OverwriteQueryDialog()
{
    qCDebug(appLog) << "OverwriteQueryDialog destroyed";
}

void OverwriteQueryDialog::setShowApplyAll(bool bShow)
{
    m_showApplyAll = bShow;
}

void OverwriteQueryDialog::showDialog(QString file, bool bDir)
{
    qCDebug(appLog) << "Showing OverwriteQueryDialog for file:" << file << "isDir:" << bDir;
    m_strFilesname = file;
    DLabel *strlabel = new DLabel;
    strlabel->setObjectName("NameLabel");
    strlabel->setFixedWidth(340);
    strlabel->setAlignment(Qt::AlignCenter);
    DFontSizeManager::instance()->bind(strlabel, DFontSizeManager::T6, QFont::Normal);

    DLabel *strlabel2 = new DLabel;
    strlabel2->setObjectName("ContentLabel");
    strlabel2->setFixedWidth(340);
    strlabel2->setAlignment(Qt::AlignCenter);
    DFontSizeManager::instance()->bind(strlabel2, DFontSizeManager::T6, QFont::Medium);
    strlabel2->setForegroundRole(DPalette::ToolTipText);

    if (bDir) {
        // 文件夹提示
        strlabel2->setText(QObject::tr("Another folder with the same name already exists, replace it?"));
        m_strDesText = strlabel2->text();
        addButton(QObject::tr("Skip", "button"));
        addButton(QObject::tr("Merge", "button"), true, DDialog::ButtonWarning);
    } else {
        // 文件提示
        strlabel2->setText(QObject::tr("Another file with the same name already exists, replace it?"));
        m_strDesText = strlabel2->text();
        addButton(QObject::tr("Skip", "button"));
        addButton(QObject::tr("Replace", "button"), true, DDialog::ButtonWarning);
    }

    DCheckBox *checkbox = nullptr;
    if (m_showApplyAll) {
        checkbox = new DCheckBox(QObject::tr("Apply to all"));
        DFontSizeManager::instance()->bind(checkbox, DFontSizeManager::T6, QFont::Medium);
        checkbox->setAccessibleName("Applyall_btn");
    }

    addContent(strlabel2, Qt::AlignHCenter);
    addContent(strlabel, Qt::AlignHCenter);
    if (checkbox) {
        addContent(checkbox, Qt::AlignHCenter);
        //setTabOrder需放在布局最后，否则不生效
        this->setTabOrder(checkbox, this->getButton(0));
    }
    this->setTabOrder(this->getButton(0), this->getButton(1));

    autoFeed(strlabel, strlabel2);

    const int mode = exec();
    m_applyAll = checkbox ? checkbox->isChecked() : false;  // 是否应用到全部文件
    qCInfo(appLog) << "Overwrite dialog result:" << mode << "applyAll:" << m_applyAll;

    if (0 == mode) {
        m_retType = OR_Skip;  // 跳过
        qCDebug(appLog) << "User selected Skip";
    } else if (1 == mode) {
        m_retType = OR_Overwrite;  // 替换
        qCDebug(appLog) << "User selected Overwrite";
    } else {
        m_retType = OR_Cancel;   // 取消
        qCDebug(appLog) << "User selected Cancel";
    }
}

Overwrite_Result OverwriteQueryDialog::getDialogResult()
{
    qCDebug(appLog) << "Getting overwrite dialog result:" << m_retType;
    return m_retType;
}

bool OverwriteQueryDialog::getApplyAll()
{
    qCDebug(appLog) << "Getting apply all setting:" << m_applyAll;
    return m_applyAll;
}

void OverwriteQueryDialog::autoFeed(DLabel *label1, DLabel *label2)
{
    qCDebug(appLog) << "Auto-feeding text for OverwriteQueryDialog";
    NewStr newstr = autoCutText(m_strDesText, label2);
    label2->setText(newstr.resultStr);
    int height_lable = newstr.strList.size() * newstr.fontHeifht;
    label2->setMinimumHeight(height_lable);

    // 字符串太长的情况下用中间使用...
    QFont font = label1->font();
    QFontMetrics elideFont(font);
    label1->setText(elideFont.elidedText(m_strFilesname, Qt::ElideMiddle, 340));
    qCDebug(appLog) << "Elided filename:" << label1->text();

    if (0 == m_iLabelOldHeight) { // 第一次exec自动调整
        qCDebug(appLog) << "First time adjusting size";
        adjustSize();
    } else {
        qCDebug(appLog) << "Adjusting height based on font change";
        setMinimumHeight(m_iDialogOldHeight - m_iLabelOldHeight - m_iLabelOld1Height - m_iCheckboxOld1Height + height_lable + 2 * newstr.fontHeifht); //字号变化后自适应调整
    }
    m_iLabelOldHeight = height_lable;
    m_iLabelOld1Height = newstr.fontHeifht;
    m_iCheckboxOld1Height = newstr.fontHeifht;
    m_iDialogOldHeight = height();
    qCDebug(appLog) << "OverwriteQueryDialog auto-feed completed, new height:" << height();
}

void OverwriteQueryDialog::changeEvent(QEvent *event)
{
    if (QEvent::FontChange == event->type()) {
        qCDebug(appLog) << "OverwriteQueryDialog font change event detected";
        Dtk::Widget::DLabel *p = findChild<Dtk::Widget::DLabel *>("ContentLabel");
        if (nullptr != p) {
            Dtk::Widget::DLabel *pNameLabel = findChild<Dtk::Widget::DLabel *>("NameLabel");
            if (nullptr != pNameLabel) {
                qCDebug(appLog) << "Updating OverwriteQueryDialog layout for font change";
                autoFeed(pNameLabel, p);
            }
        }
    }

    DDialog::changeEvent(event);
}


ConvertDialog::ConvertDialog(QWidget *parent)
    : DDialog(parent)
{
    qCDebug(appLog) << "ConvertDialog constructor";
    setFixedWidth(380); // 提示框宽度固定

    QPixmap pixmap = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_warning_32px.svg", QSize(64, 64));
    setIcon(pixmap);
    qCDebug(appLog) << "ConvertDialog initialized with icon";
}

ConvertDialog::~ConvertDialog()
{
    qCDebug(appLog) << "ConvertDialog destroyed";
}

QStringList ConvertDialog::showDialog()
{
    qCDebug(appLog) << "Showing ConvertDialog for archive format conversion";
    DLabel *strlabel = new DLabel;
    strlabel->setObjectName("ContentLabel");
    strlabel->setFixedWidth(340); // 宽度固定
    strlabel->setText(tr("Changes to archives in this file type are not supported. Please convert the archive format to save the changes."));
    m_strDesText = strlabel->text();
    strlabel->setAlignment(Qt::AlignCenter);
    strlabel->setForegroundRole(DPalette::ToolTipText);
    DFontSizeManager::instance()->bind(strlabel, DFontSizeManager::T6, QFont::Medium);

    DLabel *strlabel2 = new DLabel;
    strlabel2->setMinimumSize(QSize(112, 20));
    strlabel2->setText(tr("Convert the format to:"));
    strlabel2->setAlignment(Qt::AlignCenter);
    DFontSizeManager::instance()->bind(strlabel2, DFontSizeManager::T6, QFont::Medium);

    DRadioButton *zipBtn = new DRadioButton("ZIP");
    zipBtn->setChecked(true);
    zipBtn->setAccessibleName("ZipRadioButton");
    DRadioButton *_7zBtn = new DRadioButton("7Z");
    _7zBtn->setChecked(false);
    _7zBtn->setAccessibleName("SevenZRadioButton");

    QHBoxLayout *labelLayout = new QHBoxLayout;
    labelLayout->addStretch();
    labelLayout->addWidget(strlabel2);
    labelLayout->setSpacing(20);
    labelLayout->addWidget(zipBtn);
    labelLayout->setSpacing(20);
    labelLayout->addWidget(_7zBtn);
    labelLayout->addStretch();
    labelLayout->setContentsMargins(0, 0, 0, 0);

    DWidget *widget = new DWidget();
    widget->setLayout(labelLayout);
    addContent(strlabel, Qt::AlignHCenter); // 使用Qt::AlignHCenter效果最好
    addContent(widget, Qt::AlignHCenter);
    // 添加取消和转换按钮
    addButton(tr("Cancel", "button"));
    addButton(tr("Convert", "button"), true, DDialog::ButtonRecommend);

    // 设置焦点顺序
    setTabOrder(zipBtn, _7zBtn);
    setTabOrder(_7zBtn, getButton(0));
    setTabOrder(getButton(0), getButton(1));

    bool isZipConvert = true;
    bool is7zConvert = false;
    QString convertType;

    // 转换zip格式
    connect(zipBtn, &DRadioButton::toggled, this, [ =, &isZipConvert]() {
        isZipConvert = zipBtn->isChecked();
        qCInfo(appLog) << "zip" << isZipConvert;
    });

    // 转换为7z格式
    connect(_7zBtn, &DRadioButton::toggled, this, [ =, &is7zConvert]() {
        is7zConvert = _7zBtn->isChecked();
        qCInfo(appLog) << "7z" << is7zConvert;
    });

    autoFeed(strlabel);

    const int mode = exec();
    qCInfo(appLog) << "Convert dialog result:" << mode << "zip:" << isZipConvert << "7z:" << is7zConvert;

    QStringList typeList;
    if (QDialog::Accepted == mode) {
        if (isZipConvert) {
            typeList << "true" << "zip";
            qCDebug(appLog) << "Convert to ZIP format";
        } else if (is7zConvert) {
            typeList << "true" << "7z";
            qCDebug(appLog) << "Convert to 7Z format";
        }
    } else {
        typeList << "false" << "none";
        qCDebug(appLog) << "Convert dialog cancelled";
    }

    return typeList;
}

void ConvertDialog::autoFeed(DLabel *label)
{
    qCDebug(appLog) << "Auto-feeding text for ConvertDialog";
    NewStr newstr = autoCutText(m_strDesText, label);
    label->setText(newstr.resultStr);
    int height_lable = newstr.strList.size() * newstr.fontHeifht;
    label->setMinimumHeight(height_lable);
    if (0 == m_iLabelOldHeight) { // 第一次exec自动调整
        qCDebug(appLog) << "First time adjusting size";
        adjustSize();
    } else {
        qCDebug(appLog) << "Adjusting height based on font change";
        setMinimumHeight(m_iDialogOldHeight - m_iLabelOldHeight - m_iLabelOld1Height + height_lable + newstr.fontHeifht); //字号变化后自适应调整
    }
    m_iLabelOldHeight = height_lable;
    m_iLabelOld1Height = newstr.fontHeifht;
    m_iDialogOldHeight = height();
    qCDebug(appLog) << "ConvertDialog auto-feed completed, new height:" << height();
}

void ConvertDialog::changeEvent(QEvent *event)
{
    if (QEvent::FontChange == event->type()) {
        qCDebug(appLog) << "ConvertDialog font change event detected";
        Dtk::Widget::DLabel *p = findChild<Dtk::Widget::DLabel *>("ContentLabel");
        if (nullptr != p) {
            qCDebug(appLog) << "Updating ConvertDialog layout for font change";
            autoFeed(p);
        }
    }

    DDialog::changeEvent(event);
}


AppendDialog::AppendDialog(QWidget *parent)
    : DDialog(parent)
{
    qCDebug(appLog) << "AppendDialog constructor";
    setFixedWidth(380); // 提示框宽度固定

    QPixmap pixmap = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_warning_32px.svg", QSize(64, 64));
    setIcon(pixmap);
    qCDebug(appLog) << "AppendDialog initialized with icon";
}

AppendDialog::~AppendDialog()
{
    qCDebug(appLog) << "AppendDialog destroyed";
}

int AppendDialog::showDialog(bool bMultiplePassword)
{
    qCDebug(appLog) << "Showing AppendDialog, multiplePassword:" << bMultiplePassword;
    // 标题
    DLabel *pTitleLbl = new DLabel(this);
    pTitleLbl->setObjectName("ContentLabel");
    pTitleLbl->setFixedWidth(340);
    pTitleLbl->setForegroundRole(DPalette::ToolTipText);
//    pTitleLbl->setWordWrap(true);
    DFontSizeManager::instance()->bind(pTitleLbl, DFontSizeManager::T6, QFont::Medium);
    pTitleLbl->setText(tr("Add files to the current archive"));
    pTitleLbl->setAlignment(Qt::AlignCenter);
    m_strDesText = pTitleLbl->text();

    // 勾选密码
    DCheckBox *pSelCkb = new DCheckBox(tr("Use password"), this);
    pSelCkb->setAccessibleName("UsePasswordCheckBox");
    DFontSizeManager::instance()->bind(pSelCkb, DFontSizeManager::T6, QFont::Medium);

    // 密码输入框
    DPasswordEdit *pPasswordEdit = new DPasswordEdit(this);
    pPasswordEdit->setAccessibleName("PasswordEdit");
    pPasswordEdit->lineEdit()->setAttribute(Qt::WA_InputMethodEnabled, false); //隐藏密码时不能输入中文
    pPasswordEdit->setFocusPolicy(Qt::StrongFocus);
    pPasswordEdit->setMinimumHeight(36);
    pPasswordEdit->setFixedWidth(280);
    pPasswordEdit->setVisible(false);

    // 不支持多密码的格式不可以勾选密码框
    if (!bMultiplePassword) {
        pSelCkb->setEnabled(false);
    }

    // 密码选择框勾选之后显示密码输入框
    connect(pSelCkb, &DCheckBox::clicked, this, [ & ]() {
        if (pSelCkb->checkState() == Qt::Checked) {
            pPasswordEdit->setVisible(true);
            m_bPasswordVisible = true;
            setFixedHeight(m_iDialogOldHeight + 42);
        } else {
            pPasswordEdit->clear();     // 不勾选加密时，清空密码
            pPasswordEdit->setVisible(false);
            m_bPasswordVisible = false;
            setFixedHeight(m_iDialogOldHeight - 42);
        }
        m_iDialogOldHeight = height();
//        adjustSize();
    });

    // 布局
    addContent(pTitleLbl, Qt::AlignHCenter);
//    addSpacing(5);
    addContent(pSelCkb, Qt::AlignHCenter);
    addSpacing(5);
    addContent(pPasswordEdit, Qt::AlignHCenter);
//    addSpacing(10);

    addButton(QObject::tr("Cancel", "button"), true, DDialog::ButtonNormal);
    addButton(QObject::tr("OK", "button"), true, DDialog::ButtonRecommend);

    autoFeed(pTitleLbl);

    int iMode = exec();
    qCInfo(appLog) << "Append dialog result:" << iMode << "passwordVisible:" << m_bPasswordVisible;

    // 接收加密
    m_strPassword.clear();
    if (DDialog::Accepted == iMode) {
        m_strPassword = pPasswordEdit->text();
        qCDebug(appLog) << "Append with password:" << (!m_strPassword.isEmpty());
    }

    return iMode;
}

QString AppendDialog::password()
{
    qCDebug(appLog) << "Getting AppendDialog password (length:" << m_strPassword.length() << ")";
    return m_strPassword;
}

void AppendDialog::autoFeed(DLabel *pLabel)
{
    qCDebug(appLog) << "Auto-feeding text for AppendDialog";
    NewStr newstr = autoCutText(m_strDesText, pLabel);
    pLabel->setText(newstr.resultStr);
    int height_lable = newstr.strList.size() * newstr.fontHeifht;
    pLabel->setMinimumHeight(height_lable);
    if (0 == m_iLabelOldHeight) { // 第一次exec自动调整
        qCDebug(appLog) << "First time adjusting size";
        adjustSize();
    } else {
        qCDebug(appLog) << "Adjusting width based on font change";
        setMinimumWidth(m_iDialogOldHeight - m_iLabelOldHeight - m_iCheckboxOld1Height + height_lable + newstr.fontHeifht); //字号变化后自适应调整
    }
    m_iLabelOldHeight = height_lable;
    m_iCheckboxOld1Height = newstr.fontHeifht;
    m_iDialogOldHeight = height();
    qCDebug(appLog) << "AppendDialog auto-feed completed, new height:" << height();
}

void AppendDialog::changeEvent(QEvent *event)
{
    if (QEvent::FontChange == event->type()) {
        qCDebug(appLog) << "AppendDialog font change event detected";
        Dtk::Widget::DLabel *p = findChild<Dtk::Widget::DLabel *>("ContentLabel");
        if (nullptr != p) {
            qCDebug(appLog) << "Updating AppendDialog layout for font change";
            autoFeed(p);
        }
    }
    DDialog::changeEvent(event);
}

RenameDialog::RenameDialog(QWidget *parent)
    : DDialog(parent)
{
    qCDebug(appLog) << "RenameDialog constructor";
    m_nOkBtnIndex = -1;
    m_lineEdit = NULL;
    setFixedSize(g_nDlgWidth, g_nDlgHeight); // 提示框宽度固定
    m_isDirectory = false;
    QPixmap pixmap = UiTools::renderSVG(":assets/icons/deepin/builtin/icons/compress_warning_32px.svg", QSize(64, 64));
    setIcon(pixmap);
    qCDebug(appLog) << "RenameDialog initialized with icon";
}

RenameDialog::~RenameDialog()
{
    qCDebug(appLog) << "RenameDialog destructor";
    if(m_lineEdit)  {
        delete m_lineEdit;
        m_lineEdit = NULL;
    }
    qCDebug(appLog) << "RenameDialog destroyed";
}

int RenameDialog::showDialog(const QString &strReName, const QString &strAlias, bool isDirectory, bool isRepeat)
{
    qCDebug(appLog) << "Showing RenameDialog for:" << strReName << "isDirectory:" << isDirectory << "isRepeat:" << isRepeat;
    if(m_lineEdit == NULL) {//创建DLineEdit,设定显示规则。
        m_lineEdit = new DLineEdit(this);
        m_lineEdit->setAccessibleName("RenameEdit");
        //使用 QValidator 在输入时直接拒绝非法字符，避免在 textChanged 中 setText 导致光标跳动
        //第一位不允许空格和特殊字符，后续位不允许特殊字符（中间空格允许）
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        QRegularExpression re("^[^\\s/\\\\:*\"'?<>|\\r\\n\\t][^/\\\\:*\"'?<>|\\r\\n\\t]*$");
        m_lineEdit->lineEdit()->setValidator(new QRegularExpressionValidator(re, m_lineEdit));
#else
        QRegExp re("^[^\\s/\\\\:*\"'?<>|\\r\\n\\t][^/\\\\:*\"'?<>|\\r\\n\\t]*$");
        m_lineEdit->lineEdit()->setValidator(new QRegExpValidator(re, m_lineEdit));
#endif
        //输入字符格式与文管保持一致
        connect(m_lineEdit, &DLineEdit::textChanged,[=](){
            if(m_nOkBtnIndex >= 0) { //重命名输入文字为空时确认按钮不可点击，输入文字后恢复
                QString text = m_lineEdit->text();
                if(text.isNull()||text.isEmpty()){
                    getButton(m_nOkBtnIndex)->setEnabled(false);
                } else {
                    getButton(m_nOkBtnIndex)->setEnabled(true);
                }
            }
        });
    }
    DLabel *strlabel = new DLabel;
    strlabel->setObjectName("ContentLabel");
    strlabel->setFixedSize(g_nDlgWidth, g_nLableHeight); // 宽度固定
    strlabel->setText(tr("Rename"));
    strlabel->setAlignment(Qt::AlignCenter);
    strlabel->setForegroundRole(DPalette::ToolTipText);
    DFontSizeManager::instance()->bind(strlabel, DFontSizeManager::T6, QFont::Medium);

    m_lineEdit->setMaximumHeight(g_nLineEditHeight);
    if(strAlias.isEmpty() || strAlias.isNull()) {
        if(isDirectory) {
            m_lineEdit->setText(QFileInfo(strReName).fileName());
        } else {
            m_lineEdit->setText(QFileInfo(strReName).completeBaseName());
        }
    } else {
        if(isDirectory) {
            m_lineEdit->setText(QFileInfo(strAlias).fileName());
        } else {
            m_lineEdit->setText(QFileInfo(strAlias).completeBaseName());
        }
    }
    m_isDirectory = isDirectory;
    m_strName = strReName;

//    m_lineEdit->setClearButtonEnabled(true);
    //限制输入最大字符长度255
    if(m_isDirectory) {
        m_lineEdit->lineEdit()->setMaxLength(g_nTextLength);
    } else {
        QString strSuffix = QFileInfo(m_strName).suffix();
        if(strSuffix.isNull() || strSuffix.isEmpty()) {
            m_lineEdit->lineEdit()->setMaxLength(g_nTextLength);
        } else {
            int nLength = g_nTextLength-QFileInfo(m_strName).suffix().length()-1;
            if(nLength < 0) nLength = 0;
            m_lineEdit->lineEdit()->setMaxLength(nLength);
        }
    }
    DFontSizeManager::instance()->bind(m_lineEdit, DFontSizeManager::T6, QFont::Medium);


    QVBoxLayout *labelLayout = new QVBoxLayout;
    labelLayout->addStretch();
    labelLayout->addWidget(m_lineEdit);
    labelLayout->addStretch();
    labelLayout->setContentsMargins(0, 0, 0, 0);

    DWidget *widget = new DWidget();
    widget->setFixedWidth(360);
    widget->setLayout(labelLayout);
    addContent(strlabel, Qt::AlignHCenter); // 使用Qt::AlignHCenter效果最好
    addContent(widget, Qt::AlignHCenter);
    // 添加取消和转换按钮
    addButton(tr("Cancel", "button"));
    m_nOkBtnIndex = addButton(tr("OK", "button"), true, DDialog::ButtonRecommend);

    // 设置焦点顺序
    setTabOrder(m_lineEdit, getButton(0));
    setTabOrder(getButton(0), getButton(1));
    if(!isRepeat) {
        m_lineEdit->setFocus();
    } else {
        strlabel->setFocus();
        m_lineEdit->setAlert(true);
        m_lineEdit->showAlertMessage(tr("The name already exists"));
    }
    return  exec();

}

QString RenameDialog::getNewNameText() const
{
    qCDebug(appLog) << "Getting new name text from RenameDialog";
    if(!m_lineEdit) {
        qCWarning(appLog) << "Line edit is null, returning empty string";
        return "";
    }
    if(m_lineEdit->text().isNull() || m_lineEdit->text().isEmpty()) {
        qCDebug(appLog) << "No new name entered, returning original path";
        return QFileInfo(m_strName).absoluteFilePath();
    }
    if(m_isDirectory) {
        QString newPath = QFileInfo(m_strName).path() + QDir::separator() + m_lineEdit->text();
        qCDebug(appLog) << "New directory path:" << newPath;
        return newPath;
    } else {
        QString strSuffix = QFileInfo(m_strName).suffix();
        if(strSuffix.isNull() || strSuffix.isEmpty()) {
            QString newPath = QFileInfo(m_strName).path() + QDir::separator() + m_lineEdit->text();
            qCDebug(appLog) << "New file path (no suffix):" << newPath;
            return newPath;
        } else {
            QString newPath = QFileInfo(m_strName).path() + QDir::separator() + m_lineEdit->text() +"."+ QFileInfo(m_strName).suffix();
            qCDebug(appLog) << "New file path (with suffix):" << newPath;
            return newPath;
        }
    }
}

