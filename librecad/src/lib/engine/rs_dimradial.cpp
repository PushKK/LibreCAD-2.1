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

#include "rs_dimradial.h"

#include <iostream>
#include <cmath>

#include "rs_debug.h"
#include "rs_graphic.h"
#include "rs_line.h"
#include "rs_math.h"
#include "rs_mtext.h"
#include "rs_settings.h"
#include "rs_solid.h"
#include "rs_units.h"

RS_DimRadialData::RS_DimRadialData():
	definitionPoint(false),
	leader(0.0)
{}

/**
 * Constructor with initialisation.
 *
 * @param definitionPoint Definition point of the radial dimension.
 * @param leader Leader length.
 */
RS_DimRadialData::RS_DimRadialData(const RS_Vector& _definitionPoint,
				 double _leader):
	definitionPoint(_definitionPoint)
	,leader(_leader)
{
}

std::ostream& operator << (std::ostream& os,
								  const RS_DimRadialData& dd) {
	os << "(" << dd.definitionPoint << "/" << dd.leader << ")";
	return os;
}

/**
 * Constructor.
 *
 * @para parent Parent Entity Container.
 * @para d Common dimension geometrical data.
 * @para ed Extended geometrical data for radial dimension.
 */
RS_DimRadial::RS_DimRadial(RS_EntityContainer* parent,
                           const RS_DimensionData& d,
                           const RS_DimRadialData& ed)
        : RS_Dimension(parent, d), edata(ed) {}

RS_Entity* RS_DimRadial::clone() const {
	RS_DimRadial* d = new RS_DimRadial(*this);
	d->setOwner(isOwner());
	d->initId();
	d->detach();
	return d;
}


/**
 * @return Automatically created label for the default
 * measurement of this dimension.
 */
QString RS_DimRadial::getMeasuredLabel() {

    // Definitive dimension line:
	double dist = data.definitionPoint.distanceTo(edata.definitionPoint) * getGeneralFactor();

    RS_Graphic* graphic = getGraphic();

    QString ret;
    if (graphic) {
        int dimlunit = getGraphicVariableInt("$DIMLUNIT", 2);
        int dimdec = getGraphicVariableInt("$DIMDEC", 4);
        int dimzin = getGraphicVariableInt("$DIMZIN", 1);
        RS2::LinearFormat format = graphic->getLinearFormat(dimlunit);
        ret = RS_Units::formatLinear(dist, RS2::None, format, dimdec);
        if (format == RS2::Decimal)
            ret = stripZerosLinear(ret, dimzin);
        //verify if units are decimal and comma separator
        if (dimlunit==2){
            if (getGraphicVariableInt("$DIMDSEP", 0) == 44)
                ret.replace(QChar('.'), QChar(','));
        }
    } else {
        ret = QString("%1").arg(dist);
    }

    return ret;
}


RS_VectorSolutions RS_DimRadial::getRefPoints() const
{
		return RS_VectorSolutions({edata.definitionPoint,
												data.definitionPoint, data.middleOfText});
}


/**
 * Updates the sub entities of this dimension. Called when the
 * dimension or the position, alignment, .. changes.
 *
 * @param autoText Automatically reposition the text label
 */
void RS_DimRadial::updateDim(bool autoText) {

    RS_DEBUG->print("RS_DimRadial::update");

    clear();

    if (isUndone()) {
        return;
    }

    // Вектор от центра (data.definitionPoint) к точке на окружности (edata.definitionPoint)
    RS_Vector center = data.definitionPoint;
    RS_Vector rimPoint = edata.definitionPoint;
    double radius = center.distanceTo(rimPoint);

    if (radius < 1.0e-6) {
        return;
    }

    double angle = center.angleTo(rimPoint);
    double arrowSize = getArrowSize();
    double textHeight = getTextHeight();
    double dimGap = getDimensionLineGap();

    // Определяем, вынесен ли текст за пределы окружности
    // Если autoText == true или расстояние от центра до middleOfText больше радиуса + стрелка,
    // строим выноску с горизонтальной полкой по ГОСТ.
    bool useLeader = false;
    RS_Vector textPos = data.middleOfText;

    // Читаем настройки
    RS_SETTINGS->beginGroup("/Dimensions");
    bool isGost = (RS_SETTINGS->readEntry("/Standard", "GOST") == "GOST");
    RS_SETTINGS->endGroup();

    if (isGost && !autoText && textPos.valid) {
        if (center.distanceTo(textPos) > radius + arrowSize * 0.5) {
            useLeader = true;
        }
    }

    // Создаём текст заранее, чтобы узнать его ширину (длину полки)
    RS_MTextData textData;
    RS_SETTINGS->beginGroup("/Defaults");
    QString radPrefix = RS_SETTINGS->readEntry("/RadiusPrefix", "R");
    RS_SETTINGS->endGroup();

    QString label = getLabel();
    if (!radPrefix.isEmpty() && !label.startsWith(radPrefix, Qt::CaseInsensitive)) {
        label = radPrefix + label;
    }

    if (useLeader) {
        // 1. Точка излома выноски: проецируем или задаём по направлению луча
        // Вычисляем длину радиальной линии так, чтобы Y-координата излома совпала с уровнем полки,
        // либо выносим излом на расстояние от центра до textPos по лучу angle:
        double leaderDist = center.distanceTo(textPos);
        // Минимальный вынос за пределы дуги, чтобы поместилась стрелка снаружи или изнутри
        if (leaderDist < radius + arrowSize * 1.5) {
            leaderDist = radius + arrowSize * 1.5;
        }

        RS_Vector elbowPoint = center + RS_Vector::polar(leaderDist, angle);

        // 2. Определяем направление полки (вправо или влево от излома)
        bool dirRight = (elbowPoint.x >= center.x);
        double dirSign = dirRight ? 1.0 : -1.0;

        // 3. Рисуем размерную линию от центра до точки излома
        RS_Line* dimLine = new RS_Line(this, center, elbowPoint);
        dimLine->setPen(RS_Pen(RS2::FlagInvalid));
        dimLine->setLayer(nullptr);
        addEntity(dimLine);

        // 4. Стрелка у точки на окружности (rimPoint)
        // Если вынос длинный — ставим стрелку изнутри (от центра к краю) или снаружи.
        // По ГОСТ стрелка всегда упирается в дугу изнутри (направлена по angle):
        RS_SolidData sd;
        RS_Solid* arrow = new RS_Solid(this, sd);
        arrow->shapeArrow(rimPoint, angle, arrowSize);
        arrow->setPen(RS_Pen(RS2::FlagInvalid));
        arrow->setLayer(nullptr);
        addEntity(arrow);

        // 5. Создаём горизонтальный текст (angle = 0.0) чтобы замерить его ширину
        textData = RS_MTextData(
            elbowPoint,
            textHeight,
            0.0,
            RS_MTextData::VABottom,
            RS_MTextData::HACenter,
            RS_MTextData::LeftToRight,
            RS_MTextData::Exact,
            1.0,
            label,
            getTextStyle(),
            0.0 // Строго горизонтально по ГОСТ
        );

        RS_MText* text = new RS_MText(this, textData);
        double textWidth = text->getSize().x;
        double shelfLength = textWidth + dimGap * 2.0;

        // 6. Конечная точка горизонтальной полки и точная центровка текста над полкой
        RS_Vector shelfEnd = elbowPoint + RS_Vector(dirSign * shelfLength, 0.0);
        RS_Vector finalTextPos = elbowPoint + RS_Vector(dirSign * (shelfLength * 0.5), dimGap);

        // 7. Сдвигаем текст от elbowPoint в finalTextPos и обновляем его геометрию
        text->move(finalTextPos - elbowPoint);
        text->update();
        text->setPen(RS_Pen(RS2::FlagInvalid));
        text->setLayer(nullptr);
        addEntity(text);

        // 8. Рисуем саму горизонтальную полку
        RS_Line* shelfLine = new RS_Line(this, elbowPoint, shelfEnd);
        shelfLine->setPen(RS_Pen(RS2::FlagInvalid));
        shelfLine->setLayer(nullptr);
        addEntity(shelfLine);
    } else {
        // --- Стандартное поведение LibreCAD (когда текст внутри окружности) ---
        RS_Line* dimLine = new RS_Line(this, center, rimPoint);
        dimLine->setPen(RS_Pen(RS2::FlagInvalid));
        dimLine->setLayer(nullptr);
        addEntity(dimLine);

        RS_SolidData sd;
        RS_Solid* arrow = new RS_Solid(this, sd);
        arrow->shapeArrow(rimPoint, angle, arrowSize);
        arrow->setPen(RS_Pen(RS2::FlagInvalid));
        arrow->setLayer(nullptr);
        addEntity(arrow);

        double textAngle = RS_Math::makeAngleReadable(angle);
        RS_Vector distV = RS_Vector::polar(dimGap, textAngle + M_PI_2);
        RS_Vector tPos = autoText ? (center + rimPoint) * 0.5 + distV : textPos;

        if (autoText) {
            data.middleOfText = tPos;
        }

        textData = RS_MTextData(
            tPos,
            textHeight,
            0.0,
            RS_MTextData::VABottom,
            RS_MTextData::HACenter,
            RS_MTextData::LeftToRight,
            RS_MTextData::Exact,
            1.0,
            label,
            getTextStyle(),
            textAngle
        );

        RS_MText* text = new RS_MText(this, textData);
        text->setPen(RS_Pen(RS2::FlagInvalid));
        text->setLayer(nullptr);
        addEntity(text);
    }

    calculateBorders();
}



void RS_DimRadial::move(const RS_Vector& offset) {
    RS_Dimension::move(offset);

    edata.definitionPoint.move(offset);
    update();
}



void RS_DimRadial::rotate(const RS_Vector& center, const double& angle) {
    rotate(center,RS_Vector(angle));
}


void RS_DimRadial::rotate(const RS_Vector& center, const RS_Vector& angleVector) {
    RS_Dimension::rotate(center, angleVector);

    edata.definitionPoint.rotate(center, angleVector);
    update();
}



void RS_DimRadial::scale(const RS_Vector& center, const RS_Vector& factor) {
    RS_Dimension::scale(center, factor);

    edata.definitionPoint.scale(center, factor);
    edata.leader*=factor.x;
    update();
}



void RS_DimRadial::mirror(const RS_Vector& axisPoint1, const RS_Vector& axisPoint2) {
    RS_Dimension::mirror(axisPoint1, axisPoint2);

    edata.definitionPoint.mirror(axisPoint1, axisPoint2);
    update();
}


void RS_DimRadial::moveRef(const RS_Vector& ref, const RS_Vector& offset) {

    if (ref.distanceTo(edata.definitionPoint)<1.0e-4) {
				double d = data.definitionPoint.distanceTo(edata.definitionPoint);
				double a = data.definitionPoint.angleTo(edata.definitionPoint + offset);

				RS_Vector v = RS_Vector::polar(d, a);
		edata.definitionPoint = data.definitionPoint + v;
                updateDim(true);
    }
        else if (ref.distanceTo(data.middleOfText)<1.0e-4) {
        data.middleOfText.move(offset);
                updateDim(false);
    }
}

/**
 * Dumps the point's data to stdout.
 */
std::ostream& operator << (std::ostream& os, const RS_DimRadial& d) {
    os << " DimRadial: " << d.getData() << "\n" << d.getEData() << "\n";
    return os;
}
