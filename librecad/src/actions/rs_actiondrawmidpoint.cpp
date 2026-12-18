#include "rs_actiondrawmidpoint.h"

#include <QMouseEvent>
#include <QVector>
#include "rs_coordinateevent.h"
#include "rs_dialogfactory.h"
#include "rs_graphicview.h"
#include "rs_line.h"
#include "rs_point.h"
#include "rs_preview.h"

RS_ActionDrawMidPoint::RS_ActionDrawMidPoint(RS_EntityContainer& container,
                                             RS_GraphicView& graphicView)
    : RS_PreviewActionInterface("Draw Midpoint", container, graphicView) {
    actionType = RS2::ActionDrawMidPoint;
}

RS_Vector RS_ActionDrawMidPoint::calcMidBetweenPointAndLine(const RS_Vector& pt, RS_Line* line) const {
    if (!line || !pt.valid) return RS_Vector(false);
    // Проекция точки на прямую линии
    RS_Vector proj = line->getNearestPointOnEntity(pt, false);
    if (!proj.valid) proj = line->getMiddlePoint();
    return (pt + proj) * 0.5;
}

RS_Vector RS_ActionDrawMidPoint::calcMidBetweenTwoLines(RS_Line* l1, RS_Line* l2) const {
    if (!l1 || !l2) return RS_Vector(false);
    // Средняя точка между центрами двух отрезков (работает и для параллельных, и для непараллельных линий)
    return (l1->getMiddlePoint() + l2->getMiddlePoint()) * 0.5;
}

void RS_ActionDrawMidPoint::init(int status) {
    RS_PreviewActionInterface::init(status);

    if (status == SetFirst) {
        firstLine = nullptr;
        secondLine = nullptr;
        p1 = RS_Vector(false);
        p2 = RS_Vector(false);
        resultMid = RS_Vector(false);

        QVector<RS_Point*> selPoints;
        QVector<RS_Line*> selLines;

        for (auto* e : *container) {
            if (!e || !e->isSelected()) continue;
            if (e->rtti() == RS2::EntityPoint) {
                selPoints.append(static_cast<RS_Point*>(e));
            } else if (e->rtti() == RS2::EntityLine) {
                selLines.append(static_cast<RS_Line*>(e));
            }
        }

        auto clearSelection = [&]() {
            for (auto* p : selPoints) p->setSelected(false);
            for (auto* l : selLines) l->setSelected(false);
        };

        // Сценарий 1: выделен ровно 1 отрезок -> строим точку в его середине
        if (selPoints.isEmpty() && selLines.size() == 1) {
            resultMid = selLines[0]->getMiddlePoint();
            clearSelection();
            trigger();
            finish(false);
            return;
        }

        // Сценарий 2: выделены 2 точки -> строим среднюю точку между ними
        if (selPoints.size() == 2 && selLines.isEmpty()) {
            resultMid = (selPoints[0]->getPos() + selPoints[1]->getPos()) * 0.5;
            clearSelection();
            trigger();
            finish(false);
            return;
        }

        // Сценарий 3: выделены 1 точка и 1 отрезок -> средняя точка между точкой и линией
        if (selPoints.size() == 1 && selLines.size() == 1) {
            resultMid = calcMidBetweenPointAndLine(selPoints[0]->getPos(), selLines[0]);
            clearSelection();
            trigger();
            finish(false);
            return;
        }

        // Сценарий 4: выделены 2 отрезка -> средняя точка между двумя линиями
        if (selPoints.isEmpty() && selLines.size() == 2) {
            resultMid = calcMidBetweenTwoLines(selLines[0], selLines[1]);
            clearSelection();
            trigger();
            finish(false);
            return;
        }
    }
}

void RS_ActionDrawMidPoint::mouseMoveEvent(QMouseEvent* e) {
    if (getStatus() != SetSecond) return;

    deletePreview();
    RS_Entity* hoverEn = catchEntity(e, RS2::EntityLine);
    RS_Line* hoverLine = (hoverEn && hoverEn->rtti() == RS2::EntityLine && hoverEn != firstLine)
        ? static_cast<RS_Line*>(hoverEn)
        : nullptr;

    RS_Vector mouse = snapPoint(e);
    RS_Vector previewMid(false);
    RS_Vector refStart(false);
    RS_Vector refEnd(false);

    if (firstLine) {
        refStart = firstLine->getMiddlePoint();
        if (hoverLine) {
            // Линия + Линия
            refEnd = hoverLine->getMiddlePoint();
            previewMid = calcMidBetweenTwoLines(firstLine, hoverLine);
        } else if (mouse.valid) {
            // Линия + Точка
            refStart = firstLine->getNearestPointOnEntity(mouse, false);
            refEnd = mouse;
            previewMid = calcMidBetweenPointAndLine(mouse, firstLine);
        }
    } else if (p1.valid) {
        refStart = p1;
        if (hoverLine) {
            // Точка + Линия
            refEnd = hoverLine->getNearestPointOnEntity(p1, false);
            previewMid = calcMidBetweenPointAndLine(p1, hoverLine);
        } else if (mouse.valid) {
            // Точка + Точка
            refEnd = mouse;
            previewMid = (p1 + mouse) * 0.5;
        }
    }

    if (previewMid.valid) {
        if (refStart.valid && refEnd.valid) {
            preview->addEntity(new RS_Line(preview.get(), refStart, refEnd));
        }
        preview->addEntity(new RS_Point(preview.get(), RS_PointData(previewMid)));
        drawPreview();
    }
}

void RS_ActionDrawMidPoint::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton) {
        // Проверяем, не кликнул ли пользователь прямо по отрезку RS_Line
        RS_Entity* en = catchEntity(e, RS2::EntityLine);
        RS_Line* clickedLine = (en && en->rtti() == RS2::EntityLine)
            ? static_cast<RS_Line*>(en)
            : nullptr;

        if (getStatus() == SetFirst) {
            if (clickedLine) {
                firstLine = clickedLine;
                firstLine->setSelected(true);
                graphicView->moveRelativeZero(firstLine->getMiddlePoint());
                graphicView->redraw(RS2::RedrawDrawing);
                setStatus(SetSecond);
                return;
            }
            RS_CoordinateEvent ce(snapPoint(e));
            coordinateEvent(&ce);
        } else if (getStatus() == SetSecond) {
            if (clickedLine && clickedLine != firstLine) {
                secondLine = clickedLine;
                deletePreview();

                if (firstLine) {
                    resultMid = calcMidBetweenTwoLines(firstLine, secondLine);
                    firstLine->setSelected(false);
                } else if (p1.valid) {
                    resultMid = calcMidBetweenPointAndLine(p1, secondLine);
                }

                trigger();
                firstLine = nullptr;
                secondLine = nullptr;
                p1 = RS_Vector(false);
                setStatus(SetFirst);
                return;
            }
            RS_CoordinateEvent ce(snapPoint(e));
            coordinateEvent(&ce);
        }
    } else if (e->button() == Qt::RightButton) {
        deletePreview();
        if (firstLine) {
            firstLine->setSelected(false);
            firstLine = nullptr;
            graphicView->redraw(RS2::RedrawDrawing);
        }
        init(getStatus() - 1);
    }
}

void RS_ActionDrawMidPoint::coordinateEvent(RS_CoordinateEvent* e) {
    if (!e) return;
    RS_Vector pos = e->getCoordinate();
    if (!pos.valid) return;

    if (getStatus() == SetFirst) {
        p1 = pos;
        graphicView->moveRelativeZero(p1);
        setStatus(SetSecond);
    } else if (getStatus() == SetSecond) {
        p2 = pos;
        deletePreview();

        if (firstLine) {
            resultMid = calcMidBetweenPointAndLine(p2, firstLine);
            firstLine->setSelected(false);
            firstLine = nullptr;
        } else {
            resultMid = (p1 + p2) * 0.5;
        }

        trigger();
        p1 = RS_Vector(false);
        p2 = RS_Vector(false);
        setStatus(SetFirst);
    }
}

void RS_ActionDrawMidPoint::trigger() {
    if (!resultMid.valid) return;

    document->startUndoCycle();
    auto* pt = new RS_Point(document, RS_PointData(resultMid));
    pt->setLayerToActive();
    pt->setPenToActive();
    document->addEntity(pt);
    document->addUndoable(pt);
    document->endUndoCycle();

    graphicView->moveRelativeZero(resultMid);
    graphicView->redraw(RS2::RedrawDrawing);

    RS_DIALOGFACTORY->commandMessage(
        tr("Midpoint created at (%1, %2)").arg(resultMid.x).arg(resultMid.y)
    );
    resultMid = RS_Vector(false);
}

void RS_ActionDrawMidPoint::updateMouseButtonHints() {
    switch (getStatus()) {
        case SetFirst:
            RS_DIALOGFACTORY->updateMouseWidget(tr("Select first point or line"), tr("Cancel"));
            break;
        case SetSecond:
            RS_DIALOGFACTORY->updateMouseWidget(tr("Select second point or line"), tr("Back"));
            break;
        default:
            RS_DIALOGFACTORY->updateMouseWidget();
            break;
    }
}

void RS_ActionDrawMidPoint::updateMouseCursor() {
    graphicView->setMouseCursor(RS2::CadCursor);
}
