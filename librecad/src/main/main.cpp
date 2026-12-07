/****************************************************************************
**
** This file is part of the LibreCAD project, a 2D CAD program
**
** Copyright (C) 2015-2016 ravas (ravas@outlook.com - github.com/r-a-v-a-s)
** Copyright (C) 2010 R. van Twisk (librecad@rvt.dds.nl)
** Copyright (C) 2001-2003 RibbonSoft. All rights reserved.
**
** This file may be distributed and/or modified under the terms of the
** GNU General Public License version 2 as published by the Free Software
** Foundation and appearing in the file gpl-2.0.txt included in the
** packaging of this file.
**
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
**
** You should have received a copy of the GNU General Public License
** along with this program; if not, write to the Free Software
** Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
**
** This copyright notice MUST APPEAR in all copies of the script!
**
**********************************************************************/

#include <clocale>
#include "main.h"

#include <algorithm>
#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QObject>
#include <QPointer>
#include <QSettings>
#include <QSplashScreen>
#include <QThread>

#include "rs_fontlist.h"
#include "rs_patternlist.h"
#include "rs_settings.h"
#include "rs_system.h"
#include "rs_fileio.h"
#include "qg_dlginitial.h"

#include "qc_applicationwindow.h"
#include "rs_debug.h"

/**
 * Main. Creates Application window.
 */

static bool isPortableVersion()
{
    return QFile::exists(QCoreApplication::applicationDirPath() + "/qt.conf");
}

int main(int argc, char** argv)
{
    RS_DEBUG->setLevel(RS_Debug::D_WARNING);

    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("LibreCAD");
    QCoreApplication::setApplicationName("LibreCAD");
    QCoreApplication::setApplicationVersion(XSTR(LC_VERSION));

    QSettings settings;

    bool first_load = settings.value("Startup/FirstLoad", 1).toBool();

    const QString lpDebugSwitch0("-d"),lpDebugSwitch1("--debug") ;
    const QString help0("-h"), help1("--help");
    bool allowOptions=true;
    QList<int> argClean;
    for (int i=0; i<argc; i++)
    {
        QString argstr(argv[i]);
        if(allowOptions&&QString::compare("--", argstr)==0)
        {
            allowOptions=false;
            continue;
        }
        if (allowOptions && (help0.compare(argstr, Qt::CaseInsensitive)==0 ||
                             help1.compare(argstr, Qt::CaseInsensitive)==0 ))
        {
// Проверить и добавить tr()
            qDebug()<<"librecad::usage: <options> <dxf file>";
            qDebug()<<"-h, --help\tdisplay this message";
            qDebug()<<"";
            qDebug()<<" --help\tdisplay this message";
            qDebug()<<"-d, --debug <level>";
            RS_DEBUG->print( RS_Debug::D_NOTHING, "possible debug levels:");
            RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Nothing", RS_Debug::D_NOTHING);
            RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Critical", RS_Debug::D_CRITICAL);
            RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Error", RS_Debug::D_ERROR);
            RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Warning", RS_Debug::D_WARNING);
            RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Notice", RS_Debug::D_NOTICE);
            RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Informational", RS_Debug::D_INFORMATIONAL);
            RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Debugging", RS_Debug::D_DEBUGGING);
            exit(0);
        }
        if ( allowOptions&& (argstr.startsWith(lpDebugSwitch0, Qt::CaseInsensitive) ||
                             argstr.startsWith(lpDebugSwitch1, Qt::CaseInsensitive) ))
        {
            argClean<<i;

            // to control the level of debugging output use --debug with level 0-6, e.g. --debug3
            // for a list of debug levels use --debug?
            // if no level follows, the debugging level is set
            argstr.remove(QRegExp("^"+lpDebugSwitch0));
            argstr.remove(QRegExp("^"+lpDebugSwitch1));
            char level;
            if(argstr.size()==0)
            {
                if(i+1<argc)
                {
                    if(QRegExp("\\d*").exactMatch(argv[i+1]))
                    {
                        ++i;
                        qDebug()<<"reading "<<argv[i]<<" as debugging level";
                        level=argv[i][0];
                        argClean<<i;
                    }
                    else
                        level='3';
                }
                else
                    level='3'; //default to D_WARNING
            }
            else
                level=argstr.toStdString()[0];

            switch(level)
            {
            case '?' :
                RS_DEBUG->print( RS_Debug::D_NOTHING, "possible debug levels:");
                RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Nothing", RS_Debug::D_NOTHING);
                RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Critical", RS_Debug::D_CRITICAL);
                RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Error", RS_Debug::D_ERROR);
                RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Warning", RS_Debug::D_WARNING);
                RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Notice", RS_Debug::D_NOTICE);
                RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Informational", RS_Debug::D_INFORMATIONAL);
                RS_DEBUG->print( RS_Debug::D_NOTHING, "    %d Debugging", RS_Debug::D_DEBUGGING);
                return 0;

            case '0' + RS_Debug::D_NOTHING :
                RS_DEBUG->setLevel( RS_Debug::D_NOTHING);
                ++i;
                break;

            case '0' + RS_Debug::D_CRITICAL :
                RS_DEBUG->setLevel( RS_Debug::D_CRITICAL);
                ++i;
                break;

            case '0' + RS_Debug::D_ERROR :
                RS_DEBUG->setLevel( RS_Debug::D_ERROR);
                ++i;
                break;

            case '0' + RS_Debug::D_WARNING :
                RS_DEBUG->setLevel( RS_Debug::D_WARNING);
                ++i;
                break;

            case '0' + RS_Debug::D_NOTICE :
                RS_DEBUG->setLevel( RS_Debug::D_NOTICE);
                ++i;
                break;

            case '0' + RS_Debug::D_INFORMATIONAL :
                RS_DEBUG->setLevel( RS_Debug::D_INFORMATIONAL);
                ++i;
                break;

            case '0' + RS_Debug::D_DEBUGGING :
                RS_DEBUG->setLevel( RS_Debug::D_DEBUGGING);
                ++i;
                break;

            default :
                RS_DEBUG->setLevel(RS_Debug::D_DEBUGGING);
                break;
            }
        }
    }

    RS_DEBUG->print("param 0: %s", argv[0]);

    QFileInfo prgInfo( QFile::decodeName(argv[0]) );
    QString prgDir(prgInfo.absolutePath());
    RS_SETTINGS->init(app.organizationName(), app.applicationName());
    RS_SYSTEM->init(app.applicationName(), app.applicationVersion(), XSTR(QC_APPDIR), prgDir);

    // parse command line arguments that might not need a launched program:
    QStringList fileList = handleArgs(argc, argv, argClean);

    QString unit = settings.value("Defaults/Unit", "Invalid").toString();


    RS_DEBUG->print("main: loading translation..");

    settings.beginGroup("Appearance");
    // Берём описание языка из системы
    QString lang = settings.value("Language").toString();
    QString langCmd = settings.value("LanguageCmd").toString();

    if (lang.isEmpty()) {
        // Определяем системную локаль (например, "ru_RU" или "ru")
        QString sysLocale = QLocale::system().name(); // например, "ru_RU"
        QString shortLocale = sysLocale.section('_', 0, 0); // например, "ru"

        // Проверяем, есть ли перевод для полной локали (ru_RU) или базового языка (ru)
        if (RS_SYSTEM->getLanguageList().contains(sysLocale)) {
            lang = sysLocale;
        } else if (RS_SYSTEM->getLanguageList().contains(shortLocale)) {
            lang = shortLocale;
        } else {
            lang = "en";
        }

// Сохраняем настройки языка интерфейса
        settings.setValue("Language", lang);
    }

    if (langCmd.isEmpty()) {
        // Для команд оставляем тот же язык (если поддерживается) или "en"
        langCmd = RS_SYSTEM->getLanguageList().contains(lang) ? lang : "en";
// Сохраняем настройки языка командной строки
        settings.setValue("LanguageCmd", langCmd);
    }
    settings.endGroup();

    RS_SYSTEM->loadTranslation(lang, langCmd);
    RS_DEBUG->print("main: loading translation: OK");

    // При первом запуске показываем окно и делаем настройки:
    // show initial config dialog:
    if (first_load)
    {
        RS_DEBUG->print("main: show initial config dialog..");
        QG_DlgInitial di(nullptr);
        QPixmap pxm(":/main/intro_librecad.png");
        di.setPixmap(pxm);
        if (di.exec())
        {
            RS_SETTINGS->beginGroup("/Defaults");
            unit = RS_SETTINGS->readEntry("/Unit", "None");
            RS_SETTINGS->endGroup();
        }
        RS_DEBUG->print("main: show initial config dialog: OK");
    }

    QPointer<QSplashScreen> splash = new QSplashScreen;
    bool show_splash = (settings.value("Startup/ShowSplash", 1).toInt() != 0);

    QElapsedTimer splashTimer;
    splashTimer.start();

// Время задержки stepDelayMs
    auto updateSplash = [&](const QString& statusMsg, int percent, int stepDelayMs = 350) {
        if (!show_splash || !splash) return;
        percent = std::max(0, std::min(100, percent));

        QPixmap basePix(":/main/splash_librecad.png");
        if (!basePix.isNull()) {
            QPainter p(&basePix);
            p.setRenderHint(QPainter::Antialiasing, true);

            const int w = basePix.width();
            const int h = basePix.height();
            const int barH = 38;
            const int progH = 4;

            // Полупрозрачная тёмная плашка внизу заставки
            QRect panelRect(0, h - barH, w, barH);
            p.fillRect(panelRect, QColor(20, 24, 30, 220));

            // Тёмный фон под полосой прогресса
            QRect progBgRect(0, h - barH, w, progH);
            p.fillRect(progBgRect, QColor(45, 52, 64, 255));

            // Заполненная часть прогресс-бара (градиент от голубого к бирюзовому)
            int fillW = static_cast<int>(w * (percent / 100.0));
            if (fillW > 0) {
                QLinearGradient grad(0, 0, w, 0);
                grad.setColorAt(0.0, QColor(0, 140, 255));
                grad.setColorAt(1.0, QColor(0, 220, 180));
                p.fillRect(QRect(0, h - barH, fillW, progH), grad);
            }

            // Текст текущего этапа загрузки слева (с процентами)
            QRect textRect(12, h - barH + progH, w - 24, barH - progH);
            QFont f = p.font();
            f.setPointSize(9);
            f.setBold(true);
            p.setFont(f);
            p.setPen(Qt::white);
            p.drawText(textRect,
                       Qt::AlignVCenter | Qt::AlignLeft,
                       QString("%1 (%2%)").arg(statusMsg).arg(percent));

            // Версия сборки справа
            f.setBold(false);
            p.setFont(f);
            p.setPen(QColor(180, 200, 220));
            p.drawText(textRect,
                       Qt::AlignVCenter | Qt::AlignRight,
                       QString(app.applicationName() + " Custom"));

            splash->setPixmap(basePix);
        } else {
            splash->showMessage(QString("%1 (%2%)").arg(statusMsg).arg(percent),
                                Qt::AlignBottom | Qt::AlignLeft, Qt::white);
        }

        splash->repaint();
        for (int i = 0; i < 3; ++i) {
            app.processEvents();
        }
        if (stepDelayMs > 0) {
            QThread::msleep(stepDelayMs);
        }
    };

    if (show_splash && splash) {
        QPixmap pixmap(":/main/splash_librecad.png");
        splash->setPixmap(pixmap);
        splash->setWindowFlags(Qt::SplashScreen | Qt::WindowStaysOnTopHint);
        splash->setAttribute(Qt::WA_DeleteOnClose);
        splash->show();
        splash->raise();
        splash->repaint();
        for (int i = 0; i < 5; ++i) {
            app.processEvents();
            QThread::msleep(15);
        }

        updateSplash(QObject::tr("Init system paths and settings..."), 10);
        RS_DEBUG->print("main: splashscreen: OK");
    }

    RS_DEBUG->print("main: init fontlist..");
    updateSplash(QObject::tr("Loading Fonts (LFF)..."), 25);
    RS_FONTLIST->init();
    RS_DEBUG->print("main: init fontlist: OK");

    RS_DEBUG->print("main: init patternlist..");
    updateSplash(QObject::tr("Loading Patterns..."), 45);
    RS_PATTERNLIST->init();
    RS_DEBUG->print("main: init patternlist: OK");



    RS_DEBUG->print("main: creating main window..");
    updateSplash(QObject::tr("Creating workspace and panels..."), 65);
    QC_ApplicationWindow appWin;
    RS_DEBUG->print("main: setting caption");
//    appWin.setWindowTitle(app.applicationName());


// Проверяем - портативная ли версия
    QString mainTitle = app.applicationName();
    if (isPortableVersion()) {
        mainTitle += " [" + QObject::tr("Portable version") + "]";
    }
    appWin.setWindowTitle(mainTitle);

    RS_DEBUG->print("main: show main window");

    settings.beginGroup("Geometry");
    int windowWidth = settings.value("WindowWidth", 1024).toInt();
    int windowHeight = settings.value("WindowHeight", 1024).toInt();
    int windowX = settings.value("WindowX", 32).toInt();
    int windowY = settings.value("WindowY", 32).toInt();
    settings.endGroup();

    if (!first_load)
        appWin.resize(windowWidth, windowHeight);

    appWin.move(windowX, windowY);

    bool maximize = settings.value("Startup/Maximize", 0).toBool();

    if (maximize || first_load)
        appWin.showMaximized();
    else
        appWin.show();

    RS_DEBUG->print("main: set focus");
    appWin.setFocus();
    RS_DEBUG->print("main: creating main window: OK");

    if (show_splash)
    {
        RS_DEBUG->print("main: updating splash");
        splash->raise();
        splash->showMessage(QObject::tr("Loading..."),
                Qt::AlignRight|Qt::AlignBottom, Qt::black);
        RS_DEBUG->print("main: processing events");
        qApp->processEvents();
        RS_DEBUG->print("main: updating splash: OK");
    }

    // Set LC_NUMERIC so that entering numeric values uses . as the decimal seperator
    setlocale(LC_NUMERIC, "C");

    RS_DEBUG->print("main: loading files..");
    updateSplash(QObject::tr("Загрузка документов и плагинов..."), 85);
    bool files_loaded = false;
    for (QStringList::Iterator it = fileList.begin(); it != fileList.end(); ++it )
    {
        if (show_splash)
        {
            splash->showMessage(QObject::tr("Loading File %1..")
                    .arg(QDir::toNativeSeparators(*it)),
            Qt::AlignRight|Qt::AlignBottom, Qt::black);
            qApp->processEvents();
        }
        appWin.slotFileOpen(*it, RS2::FormatUnknown);
        files_loaded = true;
    }
    RS_DEBUG->print("main: loading files: OK");

    if (!files_loaded) {
        RS_SETTINGS->beginGroup("/Defaults");
        bool autoCreateNew = (RS_SETTINGS->readNumEntry("/AutoCreateNewDrawing", 0) != 0);
        bool showStartPage = (RS_SETTINGS->readNumEntry("/ShowStartPage", 1) != 0);
        RS_SETTINGS->endGroup();

        if (autoCreateNew) {
            appWin.slotFileNewNew();
        } else if (showStartPage) {
            appWin.slotShowStartPage();
        }
    }

    appWin.show();

   if (show_splash && splash) {
        updateSplash(QObject::tr("Готово"), 100, 150);
        const qint64 minDisplayMs = 1600; // 1.6 секунды минимум (как в FreeCAD)
        while (splashTimer.elapsed() < minDisplayMs) {
            app.processEvents();
            QThread::msleep(20);
        }
        if (splash) {
            splash->finish(&appWin);
        }
    } else if (splash) {
        delete splash;
    }

    if (first_load)
        settings.setValue("Startup/FirstLoad", 0);

    RS_DEBUG->print("main: entering Qt event loop");

    int return_code = app.exec();

    RS_DEBUG->print("main: exited Qt event loop");

    return return_code;
}



/**
 * Handles command line arguments that might not require a GUI.
 *
 * @return list of files to load on startup.
 */
QStringList handleArgs(int argc, char** argv, const QList<int>& argClean)
{
    RS_DEBUG->print("main: handling args..");
    QStringList ret;

    bool doexit = false;

    for (int i=1; i<argc; i++)
    {
        if(argClean.indexOf(i)>=0) continue;
        if (!QString(argv[i]).startsWith("-"))
        {
            QString fname = QDir::toNativeSeparators(
            QFileInfo(QFile::decodeName(argv[i])).absoluteFilePath());
            ret.append(fname);
        }
        else if (QString(argv[i])=="--exit")
        {
            doexit = true;
        }
    }
    if (doexit)
    {
        exit(0);
    }
    RS_DEBUG->print("main: handling args: OK");
    return ret;
}
