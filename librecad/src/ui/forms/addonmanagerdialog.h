#ifndef ADDONMANAGERDIALOG_H
#define ADDONMANAGERDIALOG_H

#include <QDialog>
#include <QJsonArray>
#include <QNetworkAccessManager>

class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QTextBrowser;

class AddonManagerDialog : public QDialog {
    Q_OBJECT
public:
    explicit AddonManagerDialog(QWidget* parent = nullptr);

private slots:
    void fetchCatalog();
    void onAddonSelected(int row);
    void installOrUpdateSelected();
    void removeSelected();

private:
    QString getPluginsRootDir() const;
    QString getInstalledVersion(const QString& addonId) const;
    bool extractZipArchive(const QByteArray& zipData, const QString& targetDir, const QString& addonId);
    void refreshList();

    QNetworkAccessManager* netManager = nullptr;
    QString catalogUrl;
    QJsonArray addonsList;

    QListWidget* listAddons = nullptr;
    QTextBrowser* textDetails = nullptr;
    QProgressBar* progressBar = nullptr;
    QLabel* lblStatus = nullptr;
    QPushButton* btnRefresh = nullptr;
    QPushButton* btnInstall = nullptr;
    QPushButton* btnRemove = nullptr;
};

#endif

