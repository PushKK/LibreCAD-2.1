#ifndef LC_STARTWIDGET_H
#define LC_STARTWIDGET_H

#include <QWidget>

class QCheckBox;
class QGridLayout;
class QC_ApplicationWindow;

class LC_StartWidget : public QWidget {
    Q_OBJECT

public:
    explicit LC_StartWidget(QC_ApplicationWindow* mainWin, QWidget* parent = nullptr);
    ~LC_StartWidget() override = default;

    void populateRecentFiles();

private:
    QWidget* createActionCard(const QIcon& icon,
                              const QString& title,
                              const QString& subtitle,
                              const std::function<void()>& callback);
    QWidget* createRecentCard(const QString& filePath);

    QC_ApplicationWindow* appWin;
    QGridLayout* recentGrid;
    QCheckBox* cbDontShowAgain;
};

#endif // LC_STARTWIDGET_H
