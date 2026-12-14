#ifndef RS_ACTIONMODIFYSCALEIMAGE_H
#define RS_ACTIONMODIFYSCALEIMAGE_H

#include "rs_previewactioninterface.h"
#include "rs_vector.h"

class RS_Image;

class RS_ActionModifyScaleImage : public RS_PreviewActionInterface {
    Q_OBJECT
public:
    enum Status {
        SelectImage = 0,
        SetPoint1,
        SetPoint2
    };

    RS_ActionModifyScaleImage(RS_EntityContainer& container, RS_GraphicView& graphicView);
    ~RS_ActionModifyScaleImage() override = default;

    void init(int status = 0) override;
    void trigger() override;

    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void coordinateEvent(RS_CoordinateEvent* e) override;
    void updateMouseButtonHints() override;
    void updateMouseCursor() override;

private:
    RS_Image* targetImage = nullptr;
    RS_Vector p1;
    RS_Vector p2;
};

#endif
