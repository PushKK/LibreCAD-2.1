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

#include "rs_dimdiametric.h"

#include<iostream>
#include <cmath>

#include "rs_debug.h"
#include "rs_graphic.h"
#include "rs_line.h"
#include "rs_math.h"
#include "rs_mtext.h"
#include "rs_settings.h"
#include "rs_solid.h"
#include "rs_units.h"

RS_DimDiametricData::RS_DimDiametricData():
	definitionPoint(false),
	leader(0.0)
{}

/**
 * Constructor with initialisation.
 *
 * @param definitionPoint Definition point of the diametric dimension.
 * @param leader Leader length.
 */
RS_DimDiametricData::RS_DimDiametricData(const RS_Vector& _definitionPoint,
				 double _leader):
	definitionPoint(_definitionPoint)
	,leader(_leader)
{
}

std::ostream& operator << (std::ostream& os,
								  const RS_DimDiametricData& dd) {
	os << "(" << dd.definitionPoint << "," << dd.leader << ")";
	return os;
}

/**
 * Constructor.
 *
 * @para parent Parent Entity Container.
 * @para d Common dimension geometrical data.
 * @para ed Extended geometrical data for diametric dimension.
 */
RS_DimDiametric::RS_DimDiametric(RS_EntityContainer* parent,
                           const RS_DimensionData& d,
                           const RS_DimDiametricData& ed)
        : RS_Dimension(parent, d), edata(ed) {

    calculateBorders();
}

RS_Entity* RS_DimDiametric::clone() const {
	RS_DimDiametric* d = new RS_DimDiametric(*this);
	d->setOwner(isOwner());
	d->initId();
	d->detach();
	return d;
}

/**
 * @return Automatically created label for the default
 * measurement of this dimension.
 */
QString RS_DimDiametric::getMeasuredLabel() {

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
    }
    else {
        ret = QString("%1").arg(dist);
    }

    return ret;
}



RS_VectorSolutions RS_DimDiametric::getRefPoints() const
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
void RS_DimDiametric::updateDim(bool autoText) {

    RS_DEBUG->print("RS_DimDiametric::update");

    clear();

        if (isUndone()) {
                return;
        }



    // В RS_DimDiametric две противоположные точки на окружности:
    // data.definitionPoint и edata.definitionPoint
    RS_Vector p1 = data.definitionPoint;
    RS_Vector p2 = edata.definitionPoint;
    double diameter = p1.distanceTo(p2);

    if (diameter < 1.0e-6) {
        return;
    }

    RS_Vector center = (p1 + p2) * 0.5;
    double radius = diameter * 0.5;
    double arrowSize = getArrowSize();
    double textHeight = getTextHeight();
    double dimGap = getDimensionLineGap();

    RS_Vector textPos = data.middleOfText;
    bool useLeader = false;

    // Читаем настройки
    RS_SETTINGS->beginGroup("/Dimensions");
    bool isGost = (RS_SETTINGS->readEntry("/Standard", "GOST") == "GOST");
    RS_SETTINGS->endGroup();

    if (isGost && !autoText && textPos.valid) {
        if (center.distanceTo(textPos) > radius + arrowSize * 0.5) {
            useLeader = true;
        }
    }

// Размерная надпись
    RS_SETTINGS->beginGroup("/Defaults");
    QString diamPrefix = RS_SETTINGS->readEntry("/DiameterPrefix", QString(QChar(0x2205)));
    RS_SETTINGS->endGroup();

    QString label = getLabel();
    if (!diamPrefix.isEmpty() && !label.startsWith(diamPrefix) && !label.startsWith("%%c", Qt::CaseInsensitive)) {
        label = diamPrefix + label;
    }

    if (useLeader) {
        // Выбираем ту сторону диаметра (farPt -> nearPt), которая ближе к курсору textPos
        RS_Vector farPt = p1;
        RS_Vector nearPt = p2;
        if (textPos.distanceTo(p1) < textPos.distanceTo(p2)) {
            farPt = p2;
            nearPt = p1;
        }

        double angle = farPt.angleTo(nearPt);

        // Точка излома выноски за пределами окружности
        double leaderDist = center.distanceTo(textPos);
        if (leaderDist < radius + arrowSize * 1.5) {
            leaderDist = radius + arrowSize * 1.5;
        }
        RS_Vector elbowPoint = center + RS_Vector::polar(leaderDist, angle);

        // Направление горизонтальной полки (вправо или влево от излома)
        bool dirRight = (elbowPoint.x >= center.x);
        double dirSign = dirRight ? 1.0 : -1.0;

        // 1. Размерная линия от дальней точки диаметра через ближнюю до излома
        RS_Line* dimLine = new RS_Line(this, farPt, elbowPoint);
        dimLine->setPen(RS_Pen(RS2::FlagInvalid));
        dimLine->setLayer(nullptr);
        addEntity(dimLine);

        // 2. Две стрелки на концах диаметра (упираются в дугу изнутри по ГОСТ)
        RS_SolidData sd;
        RS_Solid* arrowNear = new RS_Solid(this, sd);
        arrowNear->shapeArrow(nearPt, angle, arrowSize);
        arrowNear->setPen(RS_Pen(RS2::FlagInvalid));
        arrowNear->setLayer(nullptr);
        addEntity(arrowNear);

        RS_Solid* arrowFar = new RS_Solid(this, sd);
        arrowFar->shapeArrow(farPt, angle + M_PI, arrowSize);
        arrowFar->setPen(RS_Pen(RS2::FlagInvalid));
        arrowFar->setLayer(nullptr);
        addEntity(arrowFar);

        // 3. Строго горизонтальный текст (angle = 0.0) над полкой
        RS_MTextData textData(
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
            0.0
        );

        RS_MText* text = new RS_MText(this, textData);
        double textWidth = text->getSize().x;
        double shelfLength = textWidth + dimGap * 2.0;

        RS_Vector shelfEnd = elbowPoint + RS_Vector(dirSign * shelfLength, 0.0);
        RS_Vector finalTextPos = elbowPoint + RS_Vector(dirSign * (shelfLength * 0.5), dimGap);

        text->move(finalTextPos - elbowPoint);
        text->update();
        text->setPen(RS_Pen(RS2::FlagInvalid));
        text->setLayer(nullptr);
        addEntity(text);

        // 4. Горизонтальная полка выноски
        RS_Line* shelfLine = new RS_Line(this, elbowPoint, shelfEnd);
        shelfLine->setPen(RS_Pen(RS2::FlagInvalid));
        shelfLine->setLayer(nullptr);
        addEntity(shelfLine);
    } else {
        // --- Стандартное поведение LibreCAD (текст внутри окружности) ---
        double angle = p1.angleTo(p2);

        RS_Line* dimLine = new RS_Line(this, p1, p2);
        dimLine->setPen(RS_Pen(RS2::FlagInvalid));
        dimLine->setLayer(nullptr);
        addEntity(dimLine);

        RS_SolidData sd;
        RS_Solid* arrow1 = new RS_Solid(this, sd);
        arrow1->shapeArrow(p2, angle, arrowSize);
        arrow1->setPen(RS_Pen(RS2::FlagInvalid));
        arrow1->setLayer(nullptr);
        addEntity(arrow1);

        RS_Solid* arrow2 = new RS_Solid(this, sd);
        arrow2->shapeArrow(p1, angle + M_PI, arrowSize);
        arrow2->setPen(RS_Pen(RS2::FlagInvalid));
        arrow2->setLayer(nullptr);
        addEntity(arrow2);

        double textAngle = RS_Math::makeAngleReadable(angle);
        RS_Vector distV = RS_Vector::polar(dimGap, textAngle + M_PI_2);
        RS_Vector tPos = autoText ? center + distV : textPos;

        if (autoText) {
            data.middleOfText = tPos;
        }

        RS_MTextData textData(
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


        // Сдвигаем текст от elbowPoint в finalTextPos и обновляем его геометрию
        RS_MText* text = new RS_MText(this, textData);
        text->setPen(RS_Pen(RS2::FlagInvalid));
        text->setLayer(nullptr);
        addEntity(text);
    }

    calculateBorders();
}


void RS_DimDiametric::move(const RS_Vector& offset) {
    RS_Dimension::move(offset);

    edata.definitionPoint.move(offset);
    update();
}


void RS_DimDiametric::rotate(const RS_Vector& center, const double& angle) {
    rotate(center,RS_Vector(angle));
}

void RS_DimDiametric::rotate(const RS_Vector& center, const RS_Vector& angleVector) {
    RS_Dimension::rotate(center, angleVector);

    edata.definitionPoint.rotate(center, angleVector);
    update();
}


void RS_DimDiametric::scale(const RS_Vector& center, const RS_Vector& factor) {
    RS_Dimension::scale(center, factor);

    edata.definitionPoint.scale(center, factor);
        edata.leader*=factor.x;
    update();
}



void RS_DimDiametric::mirror(const RS_Vector& axisPoint1, const RS_Vector& axisPoint2) {
    RS_Dimension::mirror(axisPoint1, axisPoint2);

    edata.definitionPoint.mirror(axisPoint1, axisPoint2);
    update();
}



void RS_DimDiametric::moveRef(const RS_Vector& ref, const RS_Vector& offset) {

    if (ref.distanceTo(edata.definitionPoint)<1.0e-4) {
				RS_Vector c = (edata.definitionPoint + data.definitionPoint)/2.0;
                double d = c.distanceTo(edata.definitionPoint);
                double a = c.angleTo(edata.definitionPoint + offset);

				RS_Vector v = RS_Vector::polar(d, a);
        edata.definitionPoint = c + v;
				data.definitionPoint = c - v;
                updateDim(true);
    }
	else if (ref.distanceTo(data.definitionPoint)<1.0e-4) {
				RS_Vector c = (edata.definitionPoint + data.definitionPoint)/2.0;
				double d = c.distanceTo(data.definitionPoint);
				double a = c.angleTo(data.definitionPoint + offset);

				RS_Vector v = RS_Vector::polar(d, a);
		data.definitionPoint = c + v;
                edata.definitionPoint = c - v;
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
std::ostream& operator << (std::ostream& os, const RS_DimDiametric& d) {
    os << " DimDiametric: " << d.getData() << "\n" << d.getEData() << "\n";
    return os;
}
