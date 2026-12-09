#ifndef LC_ACTIONGROUPMANAGER_H
#define LC_ACTIONGROUPMANAGER_H

#include <QObject>
#include <QList>
#include <QMap>

class QActionGroup;
class QAction;

class LC_ActionGroupManager : public QObject
{
    Q_OBJECT

public:
    explicit LC_ActionGroupManager(QObject* parent);

    QActionGroup* point;
    QActionGroup* line;
    QActionGroup* arc;
    QActionGroup* circle;
    QActionGroup* ellipse;
    QActionGroup* curve;
    QActionGroup* polyline;
    QActionGroup* block;
    QActionGroup* file;
    QActionGroup* file_doc;
    QActionGroup* edit;
    QActionGroup* view;
    QActionGroup* dimension;
    QActionGroup* info;
    QActionGroup* layer;
    QActionGroup* modify;
    QActionGroup* options;
    QActionGroup* other;
    QActionGroup* restriction;
    QActionGroup* select;
    QActionGroup* snap;
    QActionGroup* snap_extras;
    QActionGroup* widgets;
    QActionGroup* help;

    QList<QActionGroup*> toolGroups();
    QMap<QString, QActionGroup*> allGroups();
    void sortGroupsByName(QList<QActionGroup*>& list);

public slots:
    void toggleExclusiveSnapMode(bool state);
    void toggleTools(bool state);

private:
    QList<bool> snap_memory;

};

#endif // LC_ACTIONGROUPMANAGER_H
