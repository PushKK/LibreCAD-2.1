#ifndef FONTVIEWER_H
#define FONTVIEWER_H

#include <QObject>
#include "qc_plugininterface.h"

class FontViewerPlugin : public QObject, public QC_PluginInterface {
    Q_OBJECT
    Q_INTERFACES(QC_PluginInterface)
    Q_PLUGIN_METADATA(IID "org.librecad.PluginInterface/1.0" FILE "fontviewer.json")

public:
    PluginCapabilities getCapabilities() const override;
    QString name() const override;
    void execComm(Document_Interface* doc, QWidget* parent, QString cmd) override;
};

#endif
