#ifndef RS_ACTIONDRAWMIDPOINT_H
#define RS_ACTIONDRAWMIDPOINT_H

#include "rs_previewactioninterface.h"
#include "rs_vector.h"

class RS_Line;

class RS_ActionDrawMidPoint : public RS_PreviewActionInterface {
    Q_OBJECT
public:
    enum Status {
        SetFirst = 0,
        SetSecond
    };

    RS_ActionDrawMidPoint(RS_EntityContainer& container, RS_GraphicView& graphicView);
    ~RS_ActionDrawMidPoint() override = default;

    void init(int status = 0) override;
    void trigger() override;

    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void coordinateEvent(RS_CoordinateEvent* e) override;
    void updateMouseButtonHints() override;
    void updateMouseCursor() override;

private:
    RS_Vector calcMidBetweenPointAndLine(const RS_Vector& pt, RS_Line* line) const;
    RS_Vector calcMidBetweenTwoLines(RS_Line* l1, RS_Line* l2) const;

    RS_Line* firstLine = nullptr;
    RS_Line* secondLine = nullptr;
    RS_Vector p1;
    RS_Vector p2;
    RS_Vector resultMid;
};

#endif
