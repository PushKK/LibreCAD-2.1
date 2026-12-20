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


#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include <cmath>
#include <iostream>
#include <QTextStream>
#include <QTextCodec>

#include "rs_font.h"
#include "rs_arc.h"
#include "rs_line.h"
#include "rs_polyline.h"
#include "rs_fontchar.h"
#include "rs_system.h"
#include "rs_math.h"
#include "rs_debug.h"

#if QT_VERSION < 0x040500
#include "emu_qt45.h"
#endif

namespace {

struct TtfOutlineContext {
    RS_FontChar* letter = nullptr;
    RS_Vector startPt;
    RS_Vector curPt;
    bool hasStart = false;
    double scale = 1.0;

    void closeIfNeeded() {
        if (hasStart && curPt.distanceTo(startPt) > 1e-4) {
            auto* line = new RS_Line{letter, {curPt, startPt}};
            line->setPen(RS_Pen(RS2::FlagInvalid));
            line->setLayer(nullptr);
            letter->addEntity(line);
        }
        hasStart = false;
    }

    void startContour(const RS_Vector& p) {
        closeIfNeeded();
        startPt = p;
        curPt = p;
        hasStart = true;
    }

    void addSegment(const RS_Vector& p) {
        if (!hasStart) {
            startContour(p);
            return;
        }
        // Фильтруем слишком мелкие шаги (< 0.08 в координатах шрифта высоты 9.0),
        // чтобы не плодить сотни микро-отрезков на мелких скруглениях
        if (curPt.distanceTo(p) > 0.08) {
            auto* line = new RS_Line{letter, {curPt, p}};
            line->setPen(RS_Pen(RS2::FlagInvalid));
            line->setLayer(nullptr);
            letter->addEntity(line);
            curPt = p;
        }
    }
};

int ftMoveTo(const FT_Vector* to, void* user) {
    auto* ctx = static_cast<TtfOutlineContext*>(user);
    ctx->startContour(RS_Vector(to->x * ctx->scale, to->y * ctx->scale));
    return 0;
}

int ftLineTo(const FT_Vector* to, void* user) {
    auto* ctx = static_cast<TtfOutlineContext*>(user);
    ctx->addSegment(RS_Vector(to->x * ctx->scale, to->y * ctx->scale));
    return 0;
}

int ftConicTo(const FT_Vector* control, const FT_Vector* to, void* user) {
    auto* ctx = static_cast<TtfOutlineContext*>(user);
    RS_Vector p0 = ctx->curPt;
    RS_Vector p1(control->x * ctx->scale, control->y * ctx->scale);
    RS_Vector p2(to->x * ctx->scale, to->y * ctx->scale);

//    const int steps = 8;
// Для скорости
    const int steps = 3;
    for (int i = 1; i <= steps; ++i) {
        double t = static_cast<double>(i) / steps;
        double u = 1.0 - t;
        RS_Vector pt = p0 * (u * u) + p1 * (2.0 * u * t) + p2 * (t * t);
        ctx->addSegment(pt);
    }
    return 0;
}

int ftCubicTo(const FT_Vector* control1, const FT_Vector* control2, const FT_Vector* to, void* user) {
    auto* ctx = static_cast<TtfOutlineContext*>(user);
    RS_Vector p0 = ctx->curPt;
    RS_Vector p1(control1->x * ctx->scale, control1->y * ctx->scale);
    RS_Vector p2(control2->x * ctx->scale, control2->y * ctx->scale);
    RS_Vector p3(to->x * ctx->scale, to->y * ctx->scale);

//    const int steps = 12;
// Для скорости
    const int steps = 4;
    for (int i = 1; i <= steps; ++i) {
        double t = static_cast<double>(i) / steps;
        double u = 1.0 - t;
        RS_Vector pt = p0 * (u * u * u)
                     + p1 * (3.0 * u * u * t)
                     + p2 * (3.0 * u * t * t)
                     + p3 * (t * t * t);
        ctx->addSegment(pt);
    }
    return 0;
}

} // namespace

static FT_Library getSharedFtLibrary() {
    static FT_Library lib = nullptr;
    if (!lib) {
        FT_Init_FreeType(&lib);
    }
    return lib;
}

bool RS_Font::readTTF(QString path) {
	ftLibrary = getSharedFtLibrary();
	if (!ftLibrary) return false;
    if (FT_New_Face(ftLibrary, path.toUtf8().constData(), 0, &ftFace) != 0) {
        // FT_Done_FreeType(ftLibrary);
        ftLibrary = nullptr;
        return false;
    }

	if (FT_Select_Charmap(ftFace, FT_ENCODING_UNICODE) != 0) {
		FT_Select_Charmap(ftFace, FT_ENCODING_MS_SYMBOL);
	}
    encoding = "UTF-8";
    isTtfFont = true;

    // Нормируем высоту шрифта к стандарту LibreCAD (9.0 единиц для заглавной буквы)
    double em = (ftFace->units_per_EM > 0) ? static_cast<double>(ftFace->units_per_EM) : 1000.0;
    ttfScale = 9.0 / (em * 0.70);

    letterSpacing = 1.2;
    wordSpacing = 4.5;
    lineSpacingFactor = 1.0;

    if (ftFace->family_name) {
        names.append(QString::fromUtf8(ftFace->family_name));
    }

    return true;
}

RS_Block* RS_Font::generateTtfFont(const QString& ch) {
    if (!isTtfFont || !ftFace || ch.isEmpty()) {
        return nullptr;
    }

	uint ucs4 = ch.toUcs4().at(0);
	FT_UInt glyphIndex = FT_Get_Char_Index(ftFace, ucs4);

	// 1. Проверка Symbol-плоскости (0xF000..0xF0FF) для старых CAD-шрифтов
	if (glyphIndex == 0 && ucs4 <= 0xFF) {
		glyphIndex = FT_Get_Char_Index(ftFace, 0xF000 | ucs4);
	}


	// 2. Маппинг Unicode GD&T -> ASCII-клавиши для шрифтов типа ANSI_GDT.ttf
	if (glyphIndex == 0 && (fileName.contains("ansi", Qt::CaseInsensitive) ||
                        fileName.contains("gdt", Qt::CaseInsensitive))) {
		uint ansiAscii = 0;
// 0x23E5 (Плоскостность) → 0x0064 ('d')
// 0x23E4 (Прямолинейность) → 0x0065 ('e')
// 0x25CB (Круглость) → 0x0066 ('f')
// 0x232D (Цилиндричность) → 0x0067 ('g')
// 0x2220 (Наклон) → 0x0068 ('h')
// 0x27C2 (Перпендикулярность) → 0x0069 ('i')
// 0x2225 (Параллельность) → 0x006A ('j')
// 0x2316 (Позиционный допуск) → 0x006B ('k')
// 0x2313 (Профиль поверхности) → 0x006C ('l')
// 0x2312 (Профиль линии) → 0x006D ('m')
// 0x2197 (Биение) → 0x006E ('n')
// 0x2330 (Полное биение) → 0x006F ('o')
// 0x232F (Симметричность) → 0x0070 ('p')
// 0x25CE (Соосность) → 0x0071 ('q')
// В коде можно использовать запись 'h' или 0x0068
        switch (ucs4) {
            case 0xFE35: ansiAscii = 'A'; break; //  ()
            case 0x2294: ansiAscii = 'C'; break; //  ()
            case 0x2300: ansiAscii = 'D'; break; // Diameter (Диаметр ⌀)
            case 0x24BB: ansiAscii = 'F'; break; // F (Ⓕ)
            case 0x24C1: ansiAscii = 'L'; break; // Least Material Condition (Ⓛ)
            case 0x24C2: ansiAscii = 'M'; break; // Maximum Material Condition (Ⓜ)
            case 0x24C5: ansiAscii = 'P'; break; // Projected Tolerance Zone (Ⓟ)
            case 0x24C4: ansiAscii = 'O'; break; //  ()
            case 0x24C8: ansiAscii = 'I'; break; // Regardless of Feature Size (Ⓢ)
            case 0x23E5: ansiAscii = 'd'; break; // Flatness (Плоскостность)
            case 0x23E4: ansiAscii = 'e'; break; // Straightness (Прямолинейность)
            case 0x25CB: ansiAscii = 'f'; break; // Circularity (Круглость)
            case 0x232D: ansiAscii = 'g'; break; // Cylindricity (Цилиндричность)
            case 0x2220: ansiAscii = 'h'; break; // Angularity (Наклон ∠)
            case 0x27C2: ansiAscii = 'i'; break; // Perpendicularity (Перпендикулярность ⊥)
            case 0x2225: ansiAscii = 'j'; break; // Parallelism (Параллельность //)
            case 0x2316: ansiAscii = 'k'; break; // Position (Позиционный допуск)
            case 0x2313: ansiAscii = 'l'; break; // Profile of a surface (Профиль поверхности)
            case 0x2312: ansiAscii = 'm'; break; // Profile of a line (Профиль линии)
            case 0x2197: ansiAscii = 'n'; break; // Circular runout (Биение ↗)
            case 0x2330: ansiAscii = 'o'; break; // Total runout (Полное биение)
            case 0x232F: ansiAscii = 'p'; break; // Symmetry (Симметричность)
            case 0x25CE: ansiAscii = 'q'; break; // Concentricity (Соосность)
            case 0x2331: ansiAscii = 'u'; break; //  ()
            case 0x2332: ansiAscii = 'v'; break; // Conical taper (Конусность)
            case 0x2333: ansiAscii = 'w'; break; // Slope (Уклон, Внутренний угол)
            default: break;
        }
		if (ansiAscii != 0) {
			glyphIndex = FT_Get_Char_Index(ftFace, ansiAscii);
			if (glyphIndex == 0) {
				glyphIndex = FT_Get_Char_Index(ftFace, 0xF000 | ansiAscii);
			}
		}
	}

	if (glyphIndex == 0) {
		return nullptr;
	}

    if (FT_Load_Glyph(ftFace, glyphIndex, FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP) != 0) {
        return nullptr;
    }

    if (ftFace->glyph->format != FT_GLYPH_FORMAT_OUTLINE) {
        return nullptr;
    }

    auto* letter = new RS_FontChar(nullptr, ch, RS_Vector(0.0, 0.0));

    TtfOutlineContext ctx;
    ctx.letter = letter;
    ctx.scale = ttfScale;

    FT_Outline_Funcs funcs;
    funcs.move_to = ftMoveTo;
    funcs.line_to = ftLineTo;
    funcs.conic_to = ftConicTo;
    funcs.cubic_to = ftCubicTo;
    funcs.shift = 0;
    funcs.delta = 0;

    FT_Outline_Decompose(&ftFace->glyph->outline, &funcs, &ctx);
    ctx.closeIfNeeded();
    
    if (letter->isEmpty()) {
        delete letter;
        return nullptr;
    }

    letter->calculateBorders();
    letterList.add(letter);
    return letter;
}


/**
 * Constructor.
 *
 * @param owner true if the font owns the letters (blocks). Otherwise
 *              the letters will be deleted when the font is deleted.
 */
RS_Font::RS_Font(const QString& fileName, bool owner)
    :	letterList(owner), fileName(fileName), fileLicense("unknown") {
    loaded = false;
    letterSpacing = 3.0;
    wordSpacing = 6.75;
    lineSpacingFactor = 1.0;
    rawLffFontList.clear();
}

// Деструктор
RS_Font::~RS_Font() {
    if (ftFace) {
        FT_Done_Face(ftFace);
        ftFace = nullptr;
    }
//    if (ftLibrary) {
        // FT_Done_FreeType(ftLibrary);
//        ftLibrary = nullptr;
//    }
}

/**
 * Loads the font into memory.
 *
 * @retval true font was already loaded or is loaded now.
 * @retval false font could not be loaded.
 */
bool RS_Font::loadFont() {
    RS_DEBUG->print("RS_Font::loadFont");

    if (loaded) {
        return true;
    }

    QString path;

    // Search for the appropriate font if we have only the name of the font:
	if (!fileName.toLower().contains(".cxf") &&
		!fileName.toLower().contains(".lff") &&
		!fileName.toLower().contains(".ttf") &&
		!fileName.toLower().contains(".otf")) {
		QStringList fonts = RS_SYSTEM->getNewFontList();
		fonts.append(RS_SYSTEM->getFontList());

		for (QStringList::Iterator it = fonts.begin(); it != fonts.end(); ++it) {
			if (QFileInfo(*it).completeBaseName().toLower() == fileName.toLower()) {
				path = *it;
				break;
			}
		}
    // We have the full path of the font:
	} else {
		path = fileName;
	}

    // No font paths found:
    if (path.isEmpty()) {
        RS_DEBUG->print(RS_Debug::D_WARNING,
                        "RS_Font::loadFont: No fonts available.");
        return false;
    }

    // Open font file:
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        RS_DEBUG->print(RS_Debug::D_WARNING,
                        "RS_Font::loadFont: Cannot open font file: %s",
                        path.toLatin1().data());
        return false;
    } else {
        RS_DEBUG->print("RS_Font::loadFont: "
                        "Successfully opened font file: %s",
                        path.toLatin1().data());
    }
    f.close();

    //if (path.contains(".cxf"))
        //readCXF(path);
    //if (path.contains(".lff"))
        //readLFF(path);

	QString lowerPath = path.toLower();
	if (lowerPath.endsWith(".cxf")) {
		readCXF(path);
	} else if (lowerPath.endsWith(".lff")) {
		readLFF(path);
	} else if (lowerPath.endsWith(".ttf") || lowerPath.endsWith(".otf")) {
		readTTF(path);
	}

    RS_Block* bk = letterList.find(QChar(0xfffd));
	if (!bk) {
        // create new letter:
		RS_FontChar* letter = new RS_FontChar(nullptr, QChar(0xfffd), RS_Vector(0.0, 0.0));
        RS_Polyline* pline = new RS_Polyline(letter, RS_PolylineData());
        pline->setPen(RS_Pen(RS2::FlagInvalid));
		pline->setLayer(nullptr);
        pline->addVertex(RS_Vector(1, 0), 0);
        pline->addVertex(RS_Vector(0, 2), 0);
        pline->addVertex(RS_Vector(1, 4), 0);
        pline->addVertex(RS_Vector(2, 2), 0);
        pline->addVertex(RS_Vector(1, 0), 0);
        letter->addEntity(pline);
        letter->calculateBorders();
        letterList.add(letter);
    }

    loaded = true;

    RS_DEBUG->print("RS_Font::loadFont OK");

    return true;
}


void RS_Font::readCXF(QString path) {
    QString line;
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    QTextStream ts(&f);

    // Read line by line until we find a new letter:
    while (!ts.atEnd()) {
        line = ts.readLine();

        if (line.isEmpty())
            continue;

        // Read font settings:
        if (line.at(0)=='#') {
            QStringList lst =
                    ( line.right(line.length()-1) ).split(':', QString::SkipEmptyParts);
            QStringList::Iterator it3 = lst.begin();

            // RVT_PORT sometimes it happens that the size is < 2
            if (lst.size()<2)
                continue;

            QString identifier = (*it3).trimmed();
            it3++;
            QString value = (*it3).trimmed();

            if (identifier.toLower()=="letterspacing") {
                letterSpacing = value.toDouble();
            } else if (identifier.toLower()=="wordspacing") {
                wordSpacing = value.toDouble();
            } else if (identifier.toLower()=="linespacingfactor") {
                lineSpacingFactor = value.toDouble();
            } else if (identifier.toLower()=="author") {
                authors.append(value);
            } else if (identifier.toLower()=="name") {
                names.append(value);
            } else if (identifier.toLower()=="encoding") {
                ts.setCodec(QTextCodec::codecForName(value.toLatin1()));
                encoding = value;
            }
        }

        // Add another letter to this font:
        else if (line.at(0)=='[') {

            // uniode character:
            QChar ch;

            // read unicode:
            QRegExp regexp("[0-9A-Fa-f]{4,4}");
            regexp.indexIn(line);
            QString cap = regexp.cap();
            if (!cap.isNull()) {
				int uCode = cap.toInt(nullptr, 16);
                ch = QChar(uCode);
            }

            // read UTF8 (LibreCAD 1 compatibility)
            else if (line.indexOf(']')>=3) {
                int i = line.indexOf(']');
                QString mid = line.mid(1, i-1);
                ch = QString::fromUtf8(mid.toLatin1()).at(0);
            }

            // read normal ascii character:
            else {
                ch = line.at(1);
            }

            // create new letter:
            RS_FontChar* letter =
					new RS_FontChar(nullptr, ch, RS_Vector(0.0, 0.0));

            // Read entities of this letter:
            QString coordsStr;
            QStringList coords;
            QStringList::Iterator it2;
            do {
                line = ts.readLine();

                if (line.isEmpty()) {
                    continue;
                }

                coordsStr = line.right(line.length()-2);
                //                coords = QStringList::split(',', coordsStr);
                coords = coordsStr.split(',', QString::SkipEmptyParts);
                it2 = coords.begin();

                // Line:
                if (line.at(0)=='L') {
                    double x1 = (*it2++).toDouble();
                    double y1 = (*it2++).toDouble();
                    double x2 = (*it2++).toDouble();
                    double y2 = (*it2).toDouble();

					RS_Line* line = new RS_Line{letter, {{x1, y1}, {x2, y2}}};
                    line->setPen(RS_Pen(RS2::FlagInvalid));
					line->setLayer(nullptr);
                    letter->addEntity(line);
                }

                // Arc:
                else if (line.at(0)=='A') {
                    double cx = (*it2++).toDouble();
                    double cy = (*it2++).toDouble();
                    double r = (*it2++).toDouble();
					double a1 = RS_Math::deg2rad((*it2++).toDouble());
					double a2 = RS_Math::deg2rad((*it2).toDouble());
                    bool reversed = (line.at(1)=='R');

                    RS_ArcData ad(RS_Vector(cx,cy),
                                  r, a1, a2, reversed);
                    RS_Arc* arc = new RS_Arc(letter, ad);
                    arc->setPen(RS_Pen(RS2::FlagInvalid));
					arc->setLayer(nullptr);
                    letter->addEntity(arc);
                }
            } while (!line.isEmpty());

            if (letter->isEmpty()) {
                delete letter;
            } else {
                letter->calculateBorders();
                letterList.add(letter);
            }
        }
    }
    f.close();
}

void RS_Font::readLFF(QString path) {
    QString line;
    QFile f(path);
    encoding = "UTF-8";
    f.open(QIODevice::ReadOnly);
    QTextStream ts(&f);

    // Read line by line until we find a new letter:
    while (!ts.atEnd()) {
        line = ts.readLine();

        if (line.isEmpty())
            continue;

        // Read font settings:
        if (line.at(0)=='#') {
            QStringList lst =line.remove(0,1).split(':', QString::SkipEmptyParts);
            //if size is < 2 is a comentary not parameter
            if (lst.size()<2)
                continue;

            QString identifier = lst.at(0).trimmed();
            QString value = lst.at(1).trimmed();

            if (identifier.toLower()=="letterspacing") {
                letterSpacing = value.toDouble();
            } else if (identifier.toLower()=="wordspacing") {
                wordSpacing = value.toDouble();
            } else if (identifier.toLower()=="linespacingfactor") {
                lineSpacingFactor = value.toDouble();
            } else if (identifier.toLower()=="author") {
                authors.append(value);
            } else if (identifier.toLower()=="name") {
                names.append(value);
            } else if (identifier.toLower()=="license") {
                fileLicense = value;
            } else if (identifier.toLower()=="encoding") {
                ts.setCodec(QTextCodec::codecForName(value.toLatin1()));
                encoding = value;
            } else if (identifier.toLower()=="created") {
                fileCreate = value;
            }
        }

        // Add another letter to this font:
        else if (line.at(0)=='[') {

            // uniode character:
            QChar ch;

            // read unicode:
            QRegExp regexp("[0-9A-Fa-f]{1,5}");
            regexp.indexIn(line);
            QString cap = regexp.cap();
            if (!cap.isNull()) {
				int uCode = cap.toInt(nullptr, 16);
                ch = QChar(uCode);
            }
            // only unicode allowed
            else {
                RS_DEBUG->print(RS_Debug::D_WARNING,"Ignoring code from LFF font file: %s",qPrintable(line));
                continue;
            }

            QStringList fontData;
            do {
                line = ts.readLine();
                if(line.isEmpty()) break;
                fontData.push_back(line);
            } while(true);
            if(fontData.size()>0) {
                rawLffFontList[QString(ch)]=fontData;
            }


        }
    }
    f.close();
}

void RS_Font::generateAllFonts(){
    // Отключаем принудительную генерацию всех символов шрифта сразу —
    // каждый символ генерируется лениво по мере необходимости в findLetter()

    //QMap<QString, QStringList>::const_iterator i = rawLffFontList.constBegin();
    //while (i != rawLffFontList.constEnd()) {
        //generateLffFont(i.key());
        //++i;
    //}
    return;
}

RS_Block* RS_Font::generateLffFont(const QString& ch){
        if(rawLffFontList.contains(ch) == false ){
                RS_DEBUG->print("RS_Font::generateLffFont(QChar %s ) : can not find the letter in given lff font file",qPrintable(ch));
				return nullptr;
        }
    // create new letter:
    RS_FontChar* letter =
			new RS_FontChar(nullptr, ch, RS_Vector(0.0, 0.0));

    // Read entities of this letter:
    QStringList vertex;
    QStringList coords;
    QStringList fontData=rawLffFontList[ch];
    QString line;

    while(fontData.isEmpty() == false) {
        line = fontData.takeFirst();

        if (line.isEmpty()) {
            continue;
        }

        // Defined char:
        if (line.at(0)=='C') {
            line.remove(0,1);
			int uCode = line.toInt(nullptr, 16);
            QChar ch = QChar(uCode);
            RS_Block* bk = letterList.find(ch);
			if (!bk && rawLffFontList.contains(ch)) {
                generateLffFont(ch);
                bk = letterList.find(ch);
            }
			if (bk) {
                RS_Entity* bk2 = bk->clone();
                bk2->setPen(RS_Pen(RS2::FlagInvalid));
				bk2->setLayer(nullptr);
                letter->addEntity(bk2);
            }
        }
        //sequence:
        else {
            vertex = line.split(';', QString::SkipEmptyParts);
            //at least is required two vertex
            if (vertex.size()<2)
                continue;
            RS_Polyline* pline = new RS_Polyline(letter, RS_PolylineData());
            pline->setPen(RS_Pen(RS2::FlagInvalid));
			pline->setLayer(nullptr);
            for (int i = 0; i < vertex.size(); ++i) {
                double x1, y1;
                double bulge = 0;

                coords = vertex.at(i).split(',', QString::SkipEmptyParts);
                //at least X,Y is required
                if (coords.size()<2)
                    continue;
                x1 = coords.at(0).toDouble();
                y1 = coords.at(1).toDouble();
                //check presence of bulge
                if (coords.size() == 3 && coords.at(2).at(0) == QChar('A')){
                    QString bulgeStr = coords.at(2);
                    bulge = bulgeStr.remove(0,1).toDouble();
                }
                pline->setNextBulge(bulge);
                pline->addVertex(RS_Vector(x1, y1), bulge);
            }
            letter->addEntity(pline);
        }

    }

    if (letter->isEmpty()) {
        delete letter;
			return nullptr;
    } else {
        letter->calculateBorders();
        letterList.add(letter);
        return letter;
    }
}


RS_Block* RS_Font::findLetter(const QString& name) {
    RS_Block* ret = letterList.find(name);
    if (ret) return ret;
    if (isTtfFont) {
        if (missingTtfChars.contains(name)) return nullptr;
        RS_Block* created = generateTtfFont(name);
        if (!created) {
            missingTtfChars.insert(name);
        }
        return created;
    }
    return generateLffFont(name);
}

/**
 * Dumps the fonts data to stdout.
 */
std::ostream& operator << (std::ostream& os, const RS_Font& f) {
    os << " Font file name: " << f.getFileName().toLatin1().data() << "\n";
    //<< (RS_BlockList&)f << "\n";
    return os;
}
