#include "lc_startwidget.h"

#include <functional>
#include <QCheckBox>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QStyle>
#include <QVBoxLayout>

#include "qc_applicationwindow.h"
#include "rs_settings.h"

LC_StartWidget::LC_StartWidget(QC_ApplicationWindow* mainWin, QWidget* parent)
    : QWidget(parent)
    , appWin(mainWin)
{
    setWindowTitle(tr("Начало"));
    setWindowIcon(QIcon(":/main/librecad.png"));

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Прокручиваемая основная область (как во FreeCAD Start Workbench)
    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);

    auto* content = new QWidget(scrollArea);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(28, 22, 28, 22);
    contentLayout->setSpacing(18);

    // Стили карточек, адаптирующиеся под светлую и тёмную тему системы
    content->setStyleSheet(
        "QPushButton#StartCard {"
        "  text-align: left;"
        "  padding: 10px 14px;"
        "  border: 1px solid palette(mid);"
        "  border-radius: 6px;"
        "  background-color: palette(button);"
        "}"
        "QPushButton#StartCard:hover {"
        "  border: 1px solid #0096ff;"
        "  background-color: palette(light);"
        "}"
        "QLabel#SectionHeader {"
        "  font-size: 16pt;"
        "  font-weight: bold;"
        "}"
    );

    // --- СЕКЦИЯ 1: НОВЫЙ ФАЙЛ ---
    auto* lblNewHeader = new QLabel(tr("Новый файл"), content);
    lblNewHeader->setObjectName("SectionHeader");
    contentLayout->addWidget(lblNewHeader);

    auto* newGrid = new QGridLayout();
    newGrid->setSpacing(12);

    newGrid->addWidget(createActionCard(
        QIcon(":/icons/new.svg"),
        tr("Новый чертёж"),
        tr("Создать новый пустой 2D-чертёж DXF"),
        [this]() {
            if (appWin) {
                appWin->slotFileNewNew();
                parentWidget()->close();
            }
        }), 0, 0);

    newGrid->addWidget(createActionCard(
        QIcon(":/icons/new_from_template.svg"),
        tr("Создать новый чертёж из шаблона"),
        tr("Выбрать рамку, формат листа и единицы из шаблона"),
        [this]() {
            if (appWin) {
                appWin->slotFileNewTemplate();
                parentWidget()->close();
            }
        }), 0, 1);

    newGrid->addWidget(createActionCard(
        QIcon(":/icons/open.svg"),
        tr("Открыть файл"),
        tr("Открыть существующий чертёж DXF, DWG или шаблон"),
        [this]() {
            if (appWin) {
                appWin->slotFileOpen();
                parentWidget()->close();
            }
        }), 0, 2);

    newGrid->addWidget(createActionCard(
        QIcon(":/icons/import.svg"),
        tr("Импорт точек ASCII"),
        tr("Загрузить координаты точек из текстового файла"),
        [this]() {
            if (appWin) {
                appWin->slotFileNewNew();
                appWin->slotImportAscii();
                parentWidget()->close();
            }
        }), 1, 0);

    newGrid->addWidget(createActionCard(
        QIcon(":/icons/help.svg"),
        tr("Справка PDF"),
        tr("Открыть руководство пользователя LibreCAD"),
        [this]() {
            if (appWin) {
                appWin->slotHelpManual();
            }
        }), 1, 1);

    contentLayout->addLayout(newGrid);

    // --- СЕКЦИЯ 2: НЕДАВНИЕ ФАЙЛЫ ---
    auto* lblRecentHeader = new QLabel(tr("Недавние файлы"), content);
    lblRecentHeader->setObjectName("SectionHeader");
    contentLayout->addWidget(lblRecentHeader);

    recentGrid = new QGridLayout();
    recentGrid->setSpacing(12);
    contentLayout->addLayout(recentGrid);
    populateRecentFiles();

    contentLayout->addStretch(1);
    scrollArea->setWidget(content);
    rootLayout->addWidget(scrollArea, 1);

    // --- НИЖНЯЯ ПАНЕЛЬ ---
    auto* bottomBar = new QFrame(this);
    bottomBar->setFrameShape(QFrame::StyledPanel);
    auto* bottomLayout = new QHBoxLayout(bottomBar);
    bottomLayout->setContentsMargins(16, 8, 16, 8);

    auto* btnPrefs = new QPushButton(QIcon(":/icons/options.svg"),
                                     tr("Настройки приложения"), bottomBar);
    connect(btnPrefs, &QPushButton::clicked, this, [this]() {
        if (appWin) {
            appWin->slotOptionsGeneral();
        }
    });

    cbDontShowAgain = new QCheckBox(
        tr("Больше не показывать эту начальную страницу (начинать с пустого экрана)"),
        bottomBar);
    RS_SETTINGS->beginGroup("/Defaults");
    bool showStart = (RS_SETTINGS->readNumEntry("/ShowStartPage", 1) != 0);
    RS_SETTINGS->endGroup();
    cbDontShowAgain->setChecked(!showStart);

    connect(cbDontShowAgain, &QCheckBox::toggled, this, [](bool checked) {
        RS_SETTINGS->beginGroup("/Defaults");
        RS_SETTINGS->writeEntry("/ShowStartPage", checked ? 0 : 1);
        RS_SETTINGS->endGroup();
    });

    bottomLayout->addWidget(btnPrefs);
    bottomLayout->addStretch(1);
    bottomLayout->addWidget(cbDontShowAgain);

    rootLayout->addWidget(bottomBar);
}

QWidget* LC_StartWidget::createActionCard(const QIcon& icon,
                                          const QString& title,
                                          const QString& subtitle,
                                          const std::function<void()>& callback)
{
    auto* btn = new QPushButton(this);
    btn->setObjectName("StartCard");
    btn->setCursor(Qt::PointingHandCursor);
    btn->setMinimumHeight(68);
    btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* lay = new QHBoxLayout(btn);
    lay->setContentsMargins(10, 8, 10, 8);
    lay->setSpacing(12);

    auto* lblIcon = new QLabel(btn);
    lblIcon->setPixmap(icon.pixmap(36, 36));
    lblIcon->setFixedSize(40, 40);
    lblIcon->setAlignment(Qt::AlignCenter);
    lblIcon->setAttribute(Qt::WA_TransparentForMouseEvents);

    auto* textLay = new QVBoxLayout();
    textLay->setSpacing(2);

    auto* lblTitle = new QLabel(QString("<b>%1</b>").arg(title), btn);
    lblTitle->setAttribute(Qt::WA_TransparentForMouseEvents);

    auto* lblSub = new QLabel(subtitle, btn);
    lblSub->setWordWrap(true);
    lblSub->setAttribute(Qt::WA_TransparentForMouseEvents);

    textLay->addWidget(lblTitle);
    textLay->addWidget(lblSub);

    lay->addWidget(lblIcon);
    lay->addLayout(textLay, 1);

    connect(btn, &QPushButton::clicked, this, callback);
    return btn;
}

QWidget* LC_StartWidget::createRecentCard(const QString& filePath) {
    QFileInfo fi(filePath);
    QString sizeStr;
    if (fi.exists()) {
        qint64 bytes = fi.size();
        if (bytes < 1024) sizeStr = QString("%1 B").arg(bytes);
        else if (bytes < 1024 * 1024) sizeStr = QString("%1 KB").arg(bytes / 1024.0, 0, 'f', 1);
        else sizeStr = QString("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 2);
    } else {
        sizeStr = tr("Файл не найден");
    }

    auto* btn = new QPushButton(this);
    btn->setObjectName("StartCard");
    btn->setCursor(Qt::PointingHandCursor);
    btn->setMinimumSize(190, 120);
    btn->setMaximumWidth(260);
    btn->setToolTip(filePath);

    auto* lay = new QVBoxLayout(btn);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(6);

    auto* lblIcon = new QLabel(btn);
    lblIcon->setPixmap(QIcon(":/main/document.png").pixmap(48, 48));
    lblIcon->setAlignment(Qt::AlignCenter);
    lblIcon->setAttribute(Qt::WA_TransparentForMouseEvents);

    auto* lblName = new QLabel(QString("<b>%1</b>").arg(fi.fileName()), btn);
    lblName->setAlignment(Qt::AlignCenter);
    lblName->setAttribute(Qt::WA_TransparentForMouseEvents);

    auto* lblInfo = new QLabel(sizeStr, btn);
    lblInfo->setAlignment(Qt::AlignCenter);
    lblInfo->setAttribute(Qt::WA_TransparentForMouseEvents);

    lay->addWidget(lblIcon, 1);
    lay->addWidget(lblName);
    lay->addWidget(lblInfo);

    connect(btn, &QPushButton::clicked, this, [this, filePath]() {
        if (appWin && QFileInfo::exists(filePath)) {
            appWin->slotFileOpen(filePath, RS2::FormatUnknown);
            parentWidget()->close();
        }
    });
    return btn;
}

void LC_StartWidget::populateRecentFiles() {
    QSettings settings;
    settings.beginGroup("RecentFiles");
    QStringList files;
    for (int i = 0; i < 12; ++i) {
        QString f = settings.value(QString("File%1").arg(i)).toString();
        if (!f.isEmpty() && QFileInfo::exists(f) && !files.contains(f)) {
            files.append(f);
        }
    }
    settings.endGroup();

    if (files.isEmpty()) {
        auto* emptyLbl = new QLabel(tr("Список недавних файлов пока пуст."), this);
        recentGrid->addWidget(emptyLbl, 0, 0);
        return;
    }

    const int cols = 4;
    for (int i = 0; i < files.size(); ++i) {
        recentGrid->addWidget(createRecentCard(files[i]), i / cols, i % cols);
    }
}
