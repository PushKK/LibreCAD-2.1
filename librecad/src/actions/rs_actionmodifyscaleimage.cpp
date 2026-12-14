#include "rs_actionmodifyscaleimage.h"

#include <QInputDialog>
#include <QMouseEvent>

#include "rs_coordinateevent.h"
#include "rs_dialogfactory.h"
#include "rs_graphicview.h"
#include "rs_image.h"
#include "rs_line.h"
#include "rs_modification.h"
#include "rs_preview.h"

RS_ActionModifyScaleImage::RS_ActionModifyScaleImage(RS_EntityContainer& container,
                                                     RS_GraphicView& graphicView)
    : RS_PreviewActionInterface("Calibrate Image", container, graphicView) {
    actionType = RS2::ActionModifyScaleImage;
}

void RS_ActionModifyScaleImage::init(int status) {
    RS_PreviewActionInterface::init(status);

    if (status == SelectImage) {
        targetImage = nullptr;
        // Проверяем, не выделено ли уже одно изображение заранее
        for (auto* e : *container) {
            if (e && e->isSelected() && e->rtti() == RS2::EntityImage) {
                targetImage = static_cast<RS_Image*>(e);
                setStatus(SetPoint1);
                return;
            }
        }
    }
}

void RS_ActionModifyScaleImage::mouseMoveEvent(QMouseEvent* e) {
    RS_Vector mouse = snapPoint(e);
    if (getStatus() == SetPoint2 && p1.valid) {
        deletePreview();
        preview->addEntity(new RS_Line(preview.get(), p1, mouse));
        drawPreview();
    }
}

void RS_ActionModifyScaleImage::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton) {
        if (getStatus() == SelectImage) {
            RS_Entity* en = catchEntity(e, RS2::EntityImage);
            if (en && en->rtti() == RS2::EntityImage) {
                targetImage = static_cast<RS_Image*>(en);
                targetImage->setSelected(true);
                graphicView->redraw(RS2::RedrawDrawing);
                setStatus(SetPoint1);
            }
        } else {
            RS_CoordinateEvent ce(snapPoint(e));
            coordinateEvent(&ce);
        }
    } else if (e->button() == Qt::RightButton) {
        deletePreview();
        init(getStatus() - 1);
    }
}

void RS_ActionModifyScaleImage::coordinateEvent(RS_CoordinateEvent* e) {
    if (!e) return;
    RS_Vector pos = e->getCoordinate();

    if (getStatus() == SetPoint1) {
        p1 = pos;
        graphicView->moveRelativeZero(p1);
        setStatus(SetPoint2);
    } else if (getStatus() == SetPoint2) {
        p2 = pos;
        deletePreview();
        trigger();
    }
}

void RS_ActionModifyScaleImage::trigger() {
    if (!targetImage || !p1.valid || !p2.valid) {
        finish(false);
        return;
    }

    double currentDist = p1.distanceTo(p2);
    if (currentDist < 1e-6) {
        RS_DIALOGFACTORY->commandMessage(tr("Points are too close to calibrate."));
        finish(false);
        return;
    }

    bool ok = false;
    double realLength = QInputDialog::getDouble(
        nullptr,
        tr("Calibrate Image Scale"),
        tr("Measured length: %1 mm\nEnter real known length (mm):").arg(currentDist, 0, 'f', 3),
        currentDist,
        0.001,
        10000000.0,
        3,
        &ok
    );

    if (ok && realLength > 0.0) {
        double factor = realLength / currentDist;

        RS_ScaleData data;
        data.referencePoint = p1;
        data.factor = RS_Vector(factor, factor);
        data.number = 0;
        data.useCurrentAttributes = false;
        data.useCurrentLayer = false;

        targetImage->setSelected(true);
        RS_Modification m(*container, graphicView);
        m.scale(data);

        graphicView->zoomAuto();
        graphicView->redraw(RS2::RedrawDrawing);

        RS_DIALOGFACTORY->commandMessage(
            tr("Image scaled by factor %1 (new reference length: %2 mm).")
                .arg(factor, 0, 'f', 5)
                .arg(realLength, 0, 'f', 3)
        );
    }

    finish(false);
}

void RS_ActionModifyScaleImage::updateMouseButtonHints() {
    switch (getStatus()) {
        case SelectImage:
            RS_DIALOGFACTORY->updateMouseWidget(tr("Select image to calibrate"), tr("Cancel"));
            break;
        case SetPoint1:
            RS_DIALOGFACTORY->updateMouseWidget(tr("Specify first point of known distance"), tr("Back"));
            break;
        case SetPoint2:
            RS_DIALOGFACTORY->updateMouseWidget(tr("Specify second point of known distance"), tr("Back"));
            break;
        default:
            RS_DIALOGFACTORY->updateMouseWidget();
            break;
    }
}

void RS_ActionModifyScaleImage::updateMouseCursor() {
    switch (getStatus()) {
        case SelectImage:
            graphicView->setMouseCursor(RS2::SelectCursor);
            break;
        case SetPoint1:
        case SetPoint2:
            graphicView->setMouseCursor(RS2::CadCursor);
            break;
        default:
            break;
    }
}
