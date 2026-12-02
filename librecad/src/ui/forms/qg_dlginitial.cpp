/****************************************************************************
**
** This file is part of the LibreCAD project, a 2D CAD program
**
** Copyright (C) 2010 R. van Twisk (librecad@rvt.dds.nl)
** Copyright (C) 2001-2003 RibbonSoft. All rights reserved.
**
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

#include "qg_dlginitial.h"

#include "rs_system.h"
#include "rs_settings.h"
#include "rs_units.h"

/*
 *  Constructs a QG_DlgInitial as a child of 'parent', with the
 *  name 'name' and widget flags set to 'f'.
 *
 *  The dialog will by default be modeless, unless you set 'modal' to
 *  true to construct a modal dialog.
 */
QG_DlgInitial::QG_DlgInitial(QWidget* parent, bool modal, Qt::WindowFlags fl)
    : QDialog(parent, fl)
{
    setModal(modal);
    setupUi(this);

    init();
}

/*
 *  Sets the strings of the subwidgets using the current
 *  language.
 */
void QG_DlgInitial::languageChange()
{
    retranslateUi(this);
}

void QG_DlgInitial::init() {

    // Заполняем список языков для GUI Language и Command Language в combobox
    QStringList languageList = RS_SYSTEM->getLanguageList();
//    QString defaultLanguage=RS_SYSTEM->symbolToLanguage(QString("en"));
//    for (QStringList::Iterator it = languageList.begin();
//        it!=languageList.end();
//        it++) {
//        QString l = RS_SYSTEM->symbolToLanguage(*it);
//        cbLanguage->addItem(l,*it);
//        cbLanguageCmd->addItem(l,*it);
//    }
    languageList.sort();
    languageList.prepend("en");

    for (const auto& lang : languageList) {
        QString l = RS_SYSTEM->symbolToLanguage(lang);
        if (!l.isEmpty() && cbLanguage->findData(lang) == -1) {
            cbLanguage->addItem(l, lang);
            cbLanguageCmd->addItem(l, lang);
        }
    }

    // Берём описание языка из системы
    QString sysLoc = QLocale::system().name();          // например, "ru_RU"
    QString shortLoc = sysLoc.section('_', 0, 0);       // например, "ru"
    QString defLang = "en";
    if (languageList.contains(sysLoc)) {
        defLang = sysLoc;
    } else if (languageList.contains(shortLoc)) {
        defLang = shortLoc;
    }

//    cbLanguage->setCurrentIndex( cbLanguage->findText(defaultLanguage) );
//    cbLanguageCmd->setCurrentIndex( cbLanguageCmd->findText(defaultLanguage) );

// Язык интерфейса
    QString langName = RS_SYSTEM->symbolToLanguage(defLang);
    int idx = cbLanguage->findText(langName);
    if (idx >= 0) cbLanguage->setCurrentIndex(idx);
// Язык командной строки
    int idxCmd = cbLanguageCmd->findText(langName);
    if (idxCmd >= 0) cbLanguageCmd->setCurrentIndex(idxCmd);


    // Default units
    for (int i=RS2::None; i<RS2::LastUnit; i++) {
        cbUnit->addItem(RS_Units::unitToString((RS2::Unit)i));
    }
//    cbUnit->setCurrentIndex( cbUnit->findText("Millimeter") );
    cbUnit->setCurrentIndex(cbUnit->findText(RS_Units::unitToString(RS2::Millimeter)));

    // Уменьшаем высоту левого баннера, чтобы он не растягивал окно по вертикали
//    for (QLabel* lbl : findChildren<QLabel*>()) {
//        if (lbl->pixmap() && !lbl->pixmap()->isNull()) {
//            QPixmap scaled = lbl->pixmap()->scaledToHeight(240, Qt::SmoothTransformation);
//            lbl->setPixmap(scaled);
//            lbl->setMinimumSize(scaled.size());
//            lbl->setMaximumSize(scaled.size());
//        }
//    }

    // Делаем окно компактным
//    for (QLabel* lbl : findChildren<QLabel*>()) {
//        if (lbl->pixmap() && !lbl->pixmap()->isNull()) {
//            QPixmap scaled = lbl->pixmap()->scaledToHeight(210, Qt::SmoothTransformation);
//            lbl->setPixmap(scaled);
//            lbl->setMinimumSize(scaled.size());
//            lbl->setMaximumSize(scaled.size());
//        } else {
//            lbl->setWordWrap(true);
//            lbl->setMinimumWidth(100);
//        }
//    }

//    setMinimumSize(0, 0);
//    if (layout()) {
//        layout()->setSizeConstraint(QLayout::SetDefaultConstraint);
//    }
//    resize(480, 240);
//    resize(560, 270);
}

void QG_DlgInitial::setText(const QString& t) {
    lWelcome->setText(t);
}

void QG_DlgInitial::setPixmap(const QPixmap& p) {
    lImage->setPixmap(p);
}

void QG_DlgInitial::ok() {
    RS_SETTINGS->beginGroup("/Appearance");
    RS_SETTINGS->writeEntry("/Language",
                            cbLanguage->itemData(cbLanguage->currentIndex()));
    RS_SETTINGS->writeEntry("/LanguageCmd",
                            cbLanguage->itemData(cbLanguage->currentIndex()));
    RS_SETTINGS->endGroup();

    RS_SETTINGS->beginGroup("/Defaults");
    RS_SETTINGS->writeEntry("/Unit", cbUnit->currentText());
    RS_SETTINGS->endGroup();
    accept();
}
