#include "fontviewer.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>
#include <QVBoxLayout>
#include <QDialog>
#include <cmath>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include "document_interface.h"

namespace {

struct GlyphItem {
    uint code = 0;
    QString charStr;
    QPainterPath path; // нормализованный контур глифа
};

// Парсинг символов из LFF / CXF шрифта
QVector<GlyphItem> loadLffGlyphs(const QString& filePath) {
    QVector<GlyphItem> result;
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return result;

    QTextStream ts(&f);
    ts.setCodec("UTF-8");

    QRegularExpression headerRe("^\\[([0-9A-Fa-f]{1,5})\\]");
    GlyphItem current;
    bool inGlyph = false;

    auto flushGlyph = [&]() {
        if (inGlyph && current.code > 0) {
            result.append(current);
        }
        current = GlyphItem();
        inGlyph = false;
    };

    while (!ts.atEnd()) {
        QString line = ts.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;

        auto m = headerRe.match(line);
        if (m.hasMatch()) {
            flushGlyph();
            bool ok = false;
            uint code = m.captured(1).toUInt(&ok, 16);
            if (ok && code > 0) {
                current.code = code;
                current.charStr = QString::fromUcs4(&code, 1);
                inGlyph = true;
            }
            continue;
        }

        if (!inGlyph || line.startsWith('C')) continue;

        // Разбор полилинии x1,y1;x2,y2...
        QStringList pts = line.split(';', QString::SkipEmptyParts);
        bool firstPt = true;
        for (const QString& ptStr : pts) {
            QStringList xy = ptStr.split(',', QString::SkipEmptyParts);
            if (xy.size() < 2) continue;
            double x = xy[0].toDouble();
            double y = -xy[1].toDouble(); // инвертируем Y для экранных координат QPainter
            if (firstPt) {
                current.path.moveTo(x, y);
                firstPt = false;
            } else {
                current.path.lineTo(x, y);
            }
        }
    }
    flushGlyph();
    return result;
}

// Контекст разбора контуров FreeType для TTF / OTF
struct FtPathCtx {
    QPainterPath* path = nullptr;
    double scale = 1.0;
};

int ftMoveToCb(const FT_Vector* to, void* user) {
    auto* ctx = static_cast<FtPathCtx*>(user);
    ctx->path->moveTo(to->x * ctx->scale, -to->y * ctx->scale);
    return 0;
}

int ftLineToCb(const FT_Vector* to, void* user) {
    auto* ctx = static_cast<FtPathCtx*>(user);
    ctx->path->lineTo(to->x * ctx->scale, -to->y * ctx->scale);
    return 0;
}

int ftConicToCb(const FT_Vector* ctrl, const FT_Vector* to, void* user) {
    auto* ctx = static_cast<FtPathCtx*>(user);
    ctx->path->quadTo(ctrl->x * ctx->scale, -ctrl->y * ctx->scale,
                      to->x * ctx->scale, -to->y * ctx->scale);
    return 0;
}

int ftCubicToCb(const FT_Vector* c1, const FT_Vector* c2, const FT_Vector* to, void* user) {
    auto* ctx = static_cast<FtPathCtx*>(user);
    ctx->path->cubicTo(c1->x * ctx->scale, -c1->y * ctx->scale,
                       c2->x * ctx->scale, -c2->y * ctx->scale,
                       to->x * ctx->scale, -to->y * ctx->scale);
    return 0;
}

// Парсинг всех символов из TTF / OTF через FreeType
QVector<GlyphItem> loadTtfGlyphs(const QString& filePath) {
    QVector<GlyphItem> result;
    FT_Library lib = nullptr;
    if (FT_Init_FreeType(&lib) != 0) return result;

    FT_Face face = nullptr;
    if (FT_New_Face(lib, filePath.toUtf8().constData(), 0, &face) != 0) {
        FT_Done_FreeType(lib);
        return result;
    }

    if (FT_Select_Charmap(face, FT_ENCODING_UNICODE) != 0) {
        FT_Select_Charmap(face, FT_ENCODING_MS_SYMBOL);
    }

    double em = (face->units_per_EM > 0) ? static_cast<double>(face->units_per_EM) : 1000.0;
    double scale = 12.0 / em;

    FT_Outline_Funcs funcs;
    funcs.move_to = ftMoveToCb;
    funcs.line_to = ftLineToCb;
    funcs.conic_to = ftConicToCb;
    funcs.cubic_to = ftCubicToCb;
    funcs.shift = 0;
    funcs.delta = 0;

    FT_UInt gindex = 0;
    FT_ULong charcode = FT_Get_First_Char(face, &gindex);
    while (gindex != 0) {
        if (FT_Load_Glyph(face, gindex, FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP) == 0 &&
            face->glyph->format == FT_GLYPH_FORMAT_OUTLINE) {
            GlyphItem item;
            item.code = static_cast<uint>(charcode);
            // Для MS_SYMBOL (0xF000..0xF0FF) показываем также младший байт
            uint displayCode = (item.code >= 0xF000 && item.code <= 0xF0FF) ? (item.code & 0xFF) : item.code;
            item.code = displayCode;
            item.charStr = QString::fromUcs4(&displayCode, 1);

            FtPathCtx ctx{ &item.path, scale };
            FT_Outline_Decompose(&face->glyph->outline, &funcs, &ctx);
            result.append(item);
        }
        charcode = FT_Get_Next_Char(face, charcode, &gindex);
    }

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return result;
}

// Рисуем мини-иконку карточки символа
QIcon renderGlyphIcon(const GlyphItem& item) {
    QPixmap pm(64, 64);
    pm.fill(Qt::white);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Рамка карточки
    p.setPen(QPen(QColor(210, 210, 210), 1));
    p.drawRect(0, 0, 63, 63);

    // Отрисовка векторного контура по центру верхней части
    QRectF br = item.path.boundingRect();
    if (!br.isEmpty() && br.width() > 0 && br.height() > 0) {
        double targetSize = 34.0;
        double s = qMin(targetSize / br.width(), targetSize / br.height());
        p.save();
        p.translate(32.0 - (br.center().x() * s), 24.0 - (br.center().y() * s));
        p.scale(s, s);
        p.setPen(QPen(Qt::black, 1.3 / s));
        p.drawPath(item.path);
        p.restore();
    }

    // Подпись Unicode-кода внизу карточки
    p.setPen(QColor(60, 60, 60));
    QFont f = p.font();
    f.setPointSize(7);
    p.setFont(f);
    QString codeLabel = QString("U+%1").arg(item.code, 4, 16, QChar('0')).toUpper();
    p.drawText(QRect(0, 46, 64, 16), Qt::AlignCenter, codeLabel);

    return QIcon(pm);
}

// Поиск всех файлов шрифтов в каталогах LibreCAD
QMap<QString, QString> findAllAvailableFonts() {
    QMap<QString, QString> found;
    QString appDir = QCoreApplication::applicationDirPath();
    QStringList searchDirs;
    searchDirs << appDir + "/resources/fonts"
               << appDir + "/../resources/fonts"
               << appDir + "/fonts"
               << QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/LibreCAD/fonts"
               << "/usr/share/librecad/fonts";

    QStringList filters;
    filters << "*.lff" << "*.LFF" << "*.ttf" << "*.TTF" << "*.otf" << "*.OTF" << "*.cxf" << "*.CXF";

    for (const QString& dirPath : searchDirs) {
        QDir dir(dirPath);
        if (!dir.exists()) continue;
        for (const QFileInfo& fi : dir.entryInfoList(filters, QDir::Files, QDir::Name)) {
            QString key = fi.fileName();
            if (!found.contains(key)) {
                found.insert(key, fi.absoluteFilePath());
            }
        }
    }
    return found;
}
} // namespace

class FontViewerDialog : public QDialog {
    Q_OBJECT
public:
    FontViewerDialog(Document_Interface* doc, QWidget* parent)
        : QDialog(parent), doc_(doc) {
        setWindowTitle(tr("Font Character Map"));
        resize(760, 540);

        auto* mainLayout = new QVBoxLayout(this);

        // Верхняя панель: выбор шрифта и фильтр поиска
        auto* topLayout = new QHBoxLayout();
        topLayout->addWidget(new QLabel(tr("Font:"), this));

        comboFonts_ = new QComboBox(this);
        comboFonts_->setMinimumWidth(260);
        topLayout->addWidget(comboFonts_);

        topLayout->addWidget(new QLabel(tr("Search (code or symbol):"), this));
        editSearch_ = new QLineEdit(this);
        editSearch_->setPlaceholderText(tr("As example: 2197, 2300, A, ⌀..."));
        topLayout->addWidget(editSearch_);

        mainLayout->addLayout(topLayout);

        // Информационная строка
        lblInfo_ = new QLabel(this);
        mainLayout->addWidget(lblInfo_);

        // Сетка карточек символов
        listWidget_ = new QListWidget(this);
        listWidget_->setViewMode(QListView::IconMode);
        listWidget_->setIconSize(QSize(64, 64));
        listWidget_->setGridSize(QSize(74, 76));
        listWidget_->setResizeMode(QListView::Adjust);
        listWidget_->setMovement(QListView::Static);
        listWidget_->setUniformItemSizes(true);
        mainLayout->addWidget(listWidget_);

        // Нижняя панель кнопок
        auto* btnLayout = new QHBoxLayout();
        lblSelected_ = new QLabel(tr("Select a symbol in the table"), this);
        btnLayout->addWidget(lblSelected_);
        btnLayout->addStretch();

        auto* btnCopy = new QPushButton(tr("Copy symbol"), this);
        auto* btnCopyCode = new QPushButton(tr("Copy code (U+XXXX)"), this);
        auto* btnInsert = new QPushButton(tr("Insert to Draw"), this);
        auto* btnClose = new QPushButton(tr("Close"), this);

        btnLayout->addWidget(btnCopy);
        btnLayout->addWidget(btnCopyCode);
        btnLayout->addWidget(btnInsert);
        btnLayout->addWidget(btnClose);
        mainLayout->addLayout(btnLayout);

        fontsMap_ = findAllAvailableFonts();
        for (auto it = fontsMap_.constBegin(); it != fontsMap_.constEnd(); ++it) {
            comboFonts_->addItem(it.key(), it.value());
        }
		connect(comboFonts_, &QComboBox::currentTextChanged, this, &FontViewerDialog::onFontChanged);
		connect(editSearch_, &QLineEdit::textChanged, this, &FontViewerDialog::rebuildGrid);
		connect(listWidget_, &QListWidget::currentItemChanged, this, &FontViewerDialog::onItemSelected);
		connect(btnCopy, &QPushButton::clicked, this, &FontViewerDialog::copySelectedChar);
		connect(btnCopyCode, &QPushButton::clicked, this, &FontViewerDialog::copySelectedCode);
		connect(btnInsert, &QPushButton::clicked, this, &FontViewerDialog::insertToDrawing);
		connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);
		if (comboFonts_->count() > 0) {
			onFontChanged(comboFonts_->currentText());
		}
	}

private:
void onFontChanged(const QString&) {
	QString path = comboFonts_->currentData().toString();
	if (path.isEmpty()) return;
	QString lower = path.toLower();
	if (lower.endsWith(".ttf") || lower.endsWith(".otf")) {
		currentGlyphs_ = loadTtfGlyphs(path);
	} else {
		currentGlyphs_ = loadLffGlyphs(path);
	}

	lblInfo_->setText(tr("File: %1 | Count of Symbols: %2").arg(path).arg(currentGlyphs_.size()));
	rebuildGrid();
}

void rebuildGrid() {
	listWidget_->clear();
	QString filter = editSearch_->text().trimmed();
	filter.remove("U+", Qt::CaseInsensitive);
	filter.remove("0x", Qt::CaseInsensitive);
	for (int i = 0; i < currentGlyphs_.size(); ++i) {
		const GlyphItem& g = currentGlyphs_[i];
		QString hexCode = QString("%1").arg(g.code, 4, 16, QChar('0')).toUpper();
		if (!filter.isEmpty()) {
			bool matchCode = hexCode.contains(filter, Qt::CaseInsensitive);
			bool matchChar = g.charStr.contains(filter, Qt::CaseSensitive);
			if (!matchCode && !matchChar) continue;
		}

		auto* item = new QListWidgetItem(renderGlyphIcon(g), QString());
		item->setData(Qt::UserRole, g.code);
		item->setData(Qt::UserRole + 1, g.charStr);
		item->setToolTip(QString("Symbol: %1\nCode: U+%2 (dec: %3)")
		.arg(g.charStr, hexCode)
		.arg(g.code));
		listWidget_->addItem(item);
		}
	}

void onItemSelected(QListWidgetItem* cur, QListWidgetItem*) {
	if (!cur) return;
		uint code = cur->data(Qt::UserRole).toUInt();
		QString ch = cur->data(Qt::UserRole + 1).toString();
		QString hex = QString("U+%1").arg(code, 4, 16, QChar('0')).toUpper();
		lblSelected_->setText(tr("Selected: [ %1 ]   Code: %2 (dec: %3)").arg(ch, hex).arg(code));
	}

void copySelectedChar() {
	QListWidgetItem* cur = listWidget_->currentItem();
	if (!cur) return;
	QApplication::clipboard()->setText(cur->data(Qt::UserRole + 1).toString());
	}

void copySelectedCode() {
	QListWidgetItem* cur = listWidget_->currentItem();
	if (!cur) return;
	uint code = cur->data(Qt::UserRole).toUInt();
	QApplication::clipboard()->setText(QString("U+%1").arg(code, 4, 16, QChar('0')).toUpper());
	}

void insertToDrawing() {
	QListWidgetItem* cur = listWidget_->currentItem();
	if (!cur || !doc_) return;
	QString ch = cur->data(Qt::UserRole + 1).toString();
	QPointF pt(0.0, 0.0);
	if (doc_->getPoint(&pt, tr("Select point to Draw insert"))) {
		QString fontBaseName = QFileInfo(comboFonts_->currentText()).completeBaseName().toLower();
		doc_->addText(ch, fontBaseName, &pt, 5.0, 0.0, DPI::HAlignLeft, DPI::VAlignBottom);
		doc_->updateView();
		}
	}

	Document_Interface* doc_ = nullptr;
	QMap<QString, QString> fontsMap_;
	QVector<GlyphItem> currentGlyphs_;
	QComboBox* comboFonts_ = nullptr;
	QLineEdit* editSearch_ = nullptr;
	QLabel* lblInfo_ = nullptr;
	QLabel* lblSelected_ = nullptr;
	QListWidget* listWidget_ = nullptr;
	};

	PluginCapabilities FontViewerPlugin::getCapabilities() const {
		PluginCapabilities pluginCapabilities;
		pluginCapabilities.menuEntryPoints
		<< PluginMenuLocation("plugins_menu", tr("Font Character Map..."));
		return pluginCapabilities;
		}
	QString FontViewerPlugin::name() const {
		return tr("Font Character Map");
		}

void FontViewerPlugin::execComm(Document_Interface* doc, QWidget* parent, QString) {
	FontViewerDialog dlg(doc, parent);
	dlg.exec();
	}

#include "fontviewer.moc"
