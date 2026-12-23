#include "addonmanagerdialog.h"

#include <QCoreApplication>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProgressBar>
#include <QPushButton>
#include <QSplitter>
#include <QStandardPaths>
#include <QtEndian>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <zlib.h>
#include <QDateTime>
#include <QUrlQuery>

#include "rs_settings.h"

namespace {

// Распаковка сырого Deflate-потока (без заголовка zlib, windowBits = -MAX_WBITS)
QByteArray inflateRawDeflate(const QByteArray& compressed, uint32_t uncompressedSize) {
    if (uncompressedSize == 0) return QByteArray();
    QByteArray out(static_cast<int>(uncompressedSize), Qt::Uninitialized);

    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(compressed.data()));
    strm.avail_in = static_cast<uInt>(compressed.size());
    strm.next_out = reinterpret_cast<Bytef*>(out.data());
    strm.avail_out = static_cast<uInt>(out.size());

    if (inflateInit2(&strm, -MAX_WBITS) != Z_OK) {
        return QByteArray();
    }
    int ret = inflate(&strm, Z_FINISH);
    inflateEnd(&strm);

    if (ret != Z_STREAM_END && ret != Z_OK) {
        return QByteArray();
    }
    return out;
}

} // namespace

AddonManagerDialog::AddonManagerDialog(QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(tr("Addon Manager (Менеджер дополнений)"));
    resize(780, 500);

    netManager = new QNetworkAccessManager(this);

    RS_SETTINGS->beginGroup("/AddonManager");
    catalogUrl = RS_SETTINGS->readEntry(
        "/CatalogUrl",
		"https://github.com/PushKK/LibreCAD-2.1_plugins"
    );
    RS_SETTINGS->endGroup();

    auto* mainLayout = new QVBoxLayout(this);

    // Верхняя панель: заголовок официального репозитория и кнопка обновления
    auto* topLayout = new QHBoxLayout();
    topLayout->addWidget(new QLabel(tr("Официальный репозиторий дополнений LibreCAD"), this));
    topLayout->addStretch();

    btnRefresh = new QPushButton(tr("Обновить список"), this);
    topLayout->addWidget(btnRefresh);
    mainLayout->addLayout(topLayout);
    
    // Центральная область: список дополнений слева, описание справа
    auto* splitter = new QSplitter(Qt::Horizontal, this);

    listAddons = new QListWidget(splitter);
    listAddons->setMinimumWidth(280);

    textDetails = new QTextBrowser(splitter);
    textDetails->setOpenExternalLinks(true);

    splitter->addWidget(listAddons);
    splitter->addWidget(textDetails);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    mainLayout->addWidget(splitter);

    // Прогресс-бар и статус
    progressBar = new QProgressBar(this);
    progressBar->setVisible(false);
    mainLayout->addWidget(progressBar);

    lblStatus = new QLabel(tr("Готово"), this);
    mainLayout->addWidget(lblStatus);

    // Нижняя панель кнопок
    auto* btnLayout = new QHBoxLayout();
    btnInstall = new QPushButton(tr("Установить"), this);
    btnRemove = new QPushButton(tr("Удалить"), this);
    auto* btnClose = new QPushButton(tr("Закрыть"), this);

    btnInstall->setEnabled(false);
    btnRemove->setEnabled(false);

    btnLayout->addWidget(btnInstall);
    btnLayout->addWidget(btnRemove);
    btnLayout->addStretch();
    btnLayout->addWidget(btnClose);
    mainLayout->addLayout(btnLayout);

    connect(btnRefresh, &QPushButton::clicked, this, &AddonManagerDialog::fetchCatalog);
    connect(listAddons, &QListWidget::currentRowChanged, this, &AddonManagerDialog::onAddonSelected);
    connect(btnInstall, &QPushButton::clicked, this, &AddonManagerDialog::installOrUpdateSelected);
    connect(btnRemove, &QPushButton::clicked, this, &AddonManagerDialog::removeSelected);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);

    fetchCatalog();
}

QString AddonManagerDialog::getPluginsRootDir() const {
    QString appDir = QCoreApplication::applicationDirPath();
    bool isPortable = QFileInfo::exists(appDir + "/qt.conf");

    if (isPortable) {
        QString p = appDir + "/resources/plugins";
        QDir().mkpath(p);
        return p;
    }

    // В обычном режиме проверяем локальную папку сборки или пользовательский каталог
    if (QDir(appDir + "/resources/plugins").exists()) {
        return appDir + "/resources/plugins";
    }
    QString userDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/LibreCAD/plugins";
    QDir().mkpath(userDir);
    return userDir;
}

QString AddonManagerDialog::getInstalledVersion(const QString& addonId) const {
    QString manifestPath = getPluginsRootDir() + "/" + addonId + "/manifest.json";
    QFile f(manifestPath);
    if (!f.open(QIODevice::ReadOnly)) return QString();

    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return QString();
    return doc.object().value("version").toString();
}

//void AddonManagerDialog::fetchCatalog() {
    //QString inputUrl = editCatalogUrl->text().trimmed();
    //if (!inputUrl.startsWith("http://") && !inputUrl.startsWith("https://")) {
        //while (inputUrl.startsWith('/')) inputUrl.remove(0, 1);
        //inputUrl = "https://github.com/" + inputUrl;
        //editCatalogUrl->setText(inputUrl);
    //}

    //RS_SETTINGS->beginGroup("/AddonManager");
    //RS_SETTINGS->writeEntry("/CatalogUrl", inputUrl);
    //RS_SETTINGS->endGroup();

//// Если пользователь ввёл обычную ссылку на репозиторий GitHub — преобразуем в raw URL к addons.json
    //QString effectiveUrl = inputUrl;
    //if (effectiveUrl.startsWith("https://github.com/") && !effectiveUrl.endsWith(".json")) {
        //if (effectiveUrl.endsWith('/')) effectiveUrl.chop(1);
        //effectiveUrl.replace("https://github.com/", "https://githubusercontent.com");
        //effectiveUrl += "/main/addons.json";
    //}
    

    //lblStatus->setText(tr("Загрузка каталога дополнений..."));
    //btnRefresh->setEnabled(false);



    //// Добавляем метку времени к URL, чтобы обойти CDN-кэш https://githubusercontent.com
    //QUrl url(effectiveUrl);
    //QUrlQuery query(url);
    //query.addQueryItem("t", QString::number(QDateTime::currentSecsSinceEpoch()));
    //url.setQuery(query);

    //QNetworkRequest req{ url };
    //req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    //req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    //req.setRawHeader("Cache-Control", "no-cache");






////    QNetworkRequest req{ QUrl(catalogUrl) };
////    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    //QNetworkReply* reply = netManager->get(req);






    
    
    
    
    


    //connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        //btnRefresh->setEnabled(true);
        //reply->deleteLater();

        //if (reply->error() != QNetworkReply::NoError) {
            //lblStatus->setText(tr("Ошибка загрузки каталога: %1").arg(reply->errorString()));
            //return;
        //}

        //QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        //if (!doc.isObject() || !doc.object().contains("addons")) {
            //lblStatus->setText(tr("Неверный формат файла addons.json"));
            //return;
        //}

        //addonsList = doc.object().value("addons").toArray();
        //refreshList();
        //lblStatus->setText(tr("Загружено дополнений: %1").arg(addonsList.size()));
    //});
//}

void AddonManagerDialog::fetchCatalog() {
    lblStatus->setText(tr("Загрузка каталога дополнений..."));
    btnRefresh->setEnabled(false);

    // Добавляем метку времени к URL, чтобы обойти CDN-кэш https://githubusercontent.com
    QUrl url(catalogUrl);
    QUrlQuery query(url);
    query.addQueryItem("t", QString::number(QDateTime::currentSecsSinceEpoch()));
    url.setQuery(query);

    QNetworkRequest req{ url };
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setRawHeader("Cache-Control", "no-cache");

    QNetworkReply* reply = netManager->get(req);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        btnRefresh->setEnabled(true);
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            lblStatus->setText(tr("Ошибка загрузки каталога: %1").arg(reply->errorString()));
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject() || !doc.object().contains("addons")) {
            lblStatus->setText(tr("Неверный формат файла addons.json"));
            return;
        }

        addonsList = doc.object().value("addons").toArray();
        refreshList();
        lblStatus->setText(tr("Загружено дополнений: %1").arg(addonsList.size()));
    });
}


void AddonManagerDialog::refreshList() {
    int prevRow = listAddons->currentRow();
    listAddons->clear();

    for (int i = 0; i < addonsList.size(); ++i) {
        QJsonObject obj = addonsList[i].toObject();
        QString id = obj.value("id").toString();
        QString name = obj.value("name").toString(id);
        QString remoteVer = obj.value("version").toString("1.0.0");
        QString localVer = getInstalledVersion(id);

        QString statusBadge;
        if (localVer.isEmpty()) {
            statusBadge = tr("[Не установлено]");
        } else if (localVer != remoteVer) {
            statusBadge = tr("[Обновление: %1 -> %2]").arg(localVer, remoteVer);
        } else {
            statusBadge = tr("[Установлено v%1]").arg(localVer);
        }

        listAddons->addItem(QString("%1  %2").arg(name, statusBadge));
    }

    if (listAddons->count() > 0) {
        int targetRow = qBound(0, prevRow, listAddons->count() - 1);
        listAddons->setCurrentRow(targetRow);
        onAddonSelected(targetRow);
    } else {
        onAddonSelected(-1);
    }
}

void AddonManagerDialog::onAddonSelected(int row) {
    if (row < 0 || row >= addonsList.size()) {
        btnInstall->setEnabled(false);
        btnRemove->setEnabled(false);
        textDetails->clear();
        return;
    }

    QJsonObject obj = addonsList[row].toObject();
    QString id = obj.value("id").toString();
    QString name = obj.value("name").toString(id);
    QString remoteVer = obj.value("version").toString("1.0.0");
    QString desc = obj.value("description").toString();
    QString localVer = getInstalledVersion(id);

    QString html = QString("<h3>%1</h3>"
                           "<p><b>ID:</b> %2<br>"
                           "<b>Доступная версия:</b> %3<br>"
                           "<b>Установленная версия:</b> %4</p>"
                           "<hr><p>%5</p>")
                       .arg(name, id, remoteVer,
                            localVer.isEmpty() ? tr("Не установлено") : localVer,
                            desc);
    textDetails->setHtml(html);

    btnInstall->setEnabled(true);
    if (localVer.isEmpty()) {
        btnInstall->setText(tr("Установить"));
        btnRemove->setEnabled(false);
    } else {
        btnInstall->setText(localVer != remoteVer ? tr("Обновить") : tr("Переустановить"));
        btnRemove->setEnabled(true);
    }
}

void AddonManagerDialog::installOrUpdateSelected() {
    int row = listAddons->currentRow();
    if (row < 0 || row >= addonsList.size()) return;

    QJsonObject obj = addonsList[row].toObject();
    QString id = obj.value("id").toString();
    QString remoteVer = obj.value("version").toString("1.0.0");

#ifdef Q_OS_WIN
    QString urlStr = obj.value("url_windows").toString();
#else
    QString urlStr = obj.value("url_linux").toString();
#endif

    if (urlStr.isEmpty()) {
        QMessageBox::warning(this, tr("Менеджер дополнений"),
                             tr("Для вашей операционной системы не указана ссылка на архив."));
        return;
    }

    btnInstall->setEnabled(false);
    btnRemove->setEnabled(false);
    progressBar->setVisible(true);
    progressBar->setValue(0);
    lblStatus->setText(tr("Скачивание %1...").arg(urlStr));

    QNetworkRequest req{ QUrl(urlStr) };
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = netManager->get(req);

    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 rec, qint64 tot) {
        if (tot > 0) {
            progressBar->setMaximum(static_cast<int>(tot));
            progressBar->setValue(static_cast<int>(rec));
        }
    });

	connect(reply, &QNetworkReply::finished, this, [this, reply, id, remoteVer, obj]() {
		progressBar->setVisible(false);
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError) {
			lblStatus->setText(tr("Ошибка скачивания: %1").arg(reply->errorString()));
			onAddonSelected(listAddons->currentRow());
			return;
			}
		QByteArray zipData = reply->readAll();
		QString targetDir = getPluginsRootDir() + "/" + id;
		QDir(targetDir).removeRecursively();
		QDir().mkpath(targetDir);
		if (!extractZipArchive(zipData, targetDir, id)) {
			lblStatus->setText(tr("Ошибка распаковки архива дополнения."));
			onAddonSelected(listAddons->currentRow());
			return;
			}

// Сохраняем/обновляем локальный manifest.json с установленной версией
		QJsonObject manifest = obj;
		manifest["version"] = remoteVer;
		QFile mf(targetDir + "/manifest.json");
		if (mf.open(QIODevice::WriteOnly)) {
			mf.write(QJsonDocument(manifest).toJson(QJsonDocument::Indented));
			mf.close();
		}
		refreshList();
		lblStatus->setText(tr("Дополнение '%1' установлено. Перезапустите LibreCAD для активации.").arg(id));
		QMessageBox::information(
			this,
			tr("Установка завершена"),
			tr("Дополнение «%1» успешно установлено в:\n%2\n\nПерезапустите LibreCAD, чтобы оно появилось в меню.")
			.arg(obj.value("name").toString(id), targetDir)
			);
		});
	}

void AddonManagerDialog::removeSelected() {
	int row = listAddons->currentRow();
	if (row < 0 || row >= addonsList.size()) return;
	QJsonObject obj = addonsList[row].toObject();
	QString id = obj.value("id").toString();
	QString name = obj.value("name").toString(id);
	if (QMessageBox::question(this, tr("Удаление дополнения"),
		tr("Удалить дополнение «%1»?").arg(name)) != QMessageBox::Yes) {
		return;
		}
	QString targetDir = getPluginsRootDir() + "/" + id;
	if (QDir(targetDir).removeRecursively()) {
		refreshList();
		lblStatus->setText(tr("Дополнение '%1' удалено. Перезапустите LibreCAD.").arg(name));
	} else {
		QMessageBox::warning(this, tr("Ошибка"),
		tr("Не удалось удалить каталог (возможно, библиотека занята процессом). Закройте LibreCAD и повторите."));
		}
	}

bool AddonManagerDialog::extractZipArchive(const QByteArray& zipData, const QString& targetDir, const QString& addonId) {
// Разбор Local File Headers (сигнатура PK\x03\x04 = 0x04034b50)
	int pos = 0;
	const int size = zipData.size();
	bool extractedAny = false;
	while (pos + 30 <= size) {
        quint32 sig = qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(zipData.constData() + pos));
        if (sig != 0x04034b50) break;
        quint16 method = qFromLittleEndian<quint16>(reinterpret_cast<const uchar*>(zipData.constData() + pos + 8));
        quint32 compSize = qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(zipData.constData() + pos + 18));
        quint32 uncompSize = qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(zipData.constData() + pos + 22));
        quint16 nameLen = qFromLittleEndian<quint16>(reinterpret_cast<const uchar*>(zipData.constData() + pos + 26));
        quint16 extraLen = qFromLittleEndian<quint16>(reinterpret_cast<const uchar*>(zipData.constData() + pos + 28));
        int nameStart = pos + 30;
		int dataStart = nameStart + nameLen + extraLen;
		if (dataStart + static_cast<int>(compSize) > size) break;
		QString entryName = QString::fromUtf8(zipData.constData() + nameStart, nameLen);
		QByteArray compBytes = zipData.mid(dataStart, static_cast<int>(compSize));
		// Если внутри архива файлы лежат в подпапке /..., убираем дублирующий префикс
		if (entryName.startsWith(addonId + "/")) {
			entryName.remove(0, addonId.length() + 1);
			}
		if (!entryName.isEmpty() && !entryName.contains("..")) {
			QString outPath = targetDir + "/" + entryName;
			if (entryName.endsWith('/')) {
				QDir().mkpath(outPath);
			} else {
				QDir().mkpath(QFileInfo(outPath).absolutePath());
				QByteArray fileContent;
				if (method == 0) {
					fileContent = compBytes; // Stored (без сжатия)
				} else if (method == 8) {
					fileContent = inflateRawDeflate(compBytes, uncompSize); // Deflate
					}
				if (!fileContent.isEmpty() || uncompSize == 0) {
					QFile outFile(outPath);
					if (outFile.open(QIODevice::WriteOnly)) {
						outFile.write(fileContent);
						outFile.close();
#ifndef Q_OS_WIN
if (outPath.endsWith(".so")) {
	outFile.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
	QFileDevice::ReadGroup | QFileDevice::ExeGroup |
	QFileDevice::ReadOther | QFileDevice::ExeOther);
	}
#endif
extractedAny = true;
}
}
}
}
pos = dataStart + static_cast<int>(compSize);
}
return extractedAny;
}
