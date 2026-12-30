#include <QtWidgets>
#include <LayerShellQt/Window>

static int CW = 100, CH = 108;
static QColor accent;   // invalid = follow the system palette
static const int ICON = 56, PAD = 8;

struct Item { QString path, name, label; QIcon icon; QPoint cell; };

static QString desktopKey(const QString &path, const QString &key) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    bool in = false;
    while (!f.atEnd()) {
        QString l = QString::fromUtf8(f.readLine()).trimmed();
        if (l.startsWith('[')) in = (l == "[Desktop Entry]");
        else if (in && l.section('=', 0, 0).trimmed() == key) return l.section('=', 1).trimmed();
    }
    return {};
}

static QString gnomeTheme() {
    QProcess g;
    g.start("gsettings", {"get", "org.gnome.desktop.interface", "icon-theme"});
    g.waitForFinished(1000);
    return QString::fromUtf8(g.readAllStandardOutput()).trimmed().remove('\'');
}

static void applySettings() {
    QSettings s("deskicons", "settings");
    accent = QColor(s.value("color").toString());
    QString theme = s.value("theme").toString();
    if (theme.isEmpty()) theme = gnomeTheme();
    if (!theme.isEmpty()) QIcon::setThemeName(theme);
    QString saved = s.value("font").toString();
    QFont f;
    if (!saved.isEmpty() && f.fromString(saved)) QApplication::setFont(f);
    QFontMetrics fm(QApplication::font());
    CW = qMax(100, fm.height() * 6);
    CH = ICON + 18 + 2 * fm.height();
}

static QString desktopThemeDirs(const QString &index) {
    QSettings t(index, QSettings::IniFormat);
    return t.value("Icon Theme/Directories").toStringList().join(',');
}

class Desktop : public QWidget {
    QDir dir{QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)};
    QSettings store{"deskicons", "positions"};
    QList<Item> items;
    QSet<QString> sel, base;
    QFileSystemWatcher watch;
    QPoint press, now;
    bool dragging = false, banding = false;

    int cols() const { return qMax(1, (width() - 2 * PAD) / CW); }
    int rows() const { return qMax(1, (height() - 2 * PAD) / CH); }
    int cw() const { return (width() - 2 * PAD) / cols(); }
    int ch() const { return (height() - 2 * PAD) / rows(); }
    QRect rectOf(QPoint c) const { return {PAD + c.x() * cw(), PAD + c.y() * ch(), cw(), ch()}; }
    int at(QPoint p) const {
        for (int i = 0; i < items.size(); ++i)
            if (rectOf(items[i].cell).adjusted(6, 2, -6, -2).contains(p)) return i;
        return -1;
    }
    // Nearest unused cell, searching outward from the wanted one
    QPoint freeCell(QPoint want, const QList<QPoint> &used) const {
        QPoint best = want; int score = INT_MAX;
        for (int x = 0; x < cols(); ++x)
            for (int y = 0; y < rows(); ++y) {
                int d = (QPoint(x, y) - want).manhattanLength();
                if (d < score && !used.contains({x, y})) { best = {x, y}; score = d; }
            }
        return best;
    }
    void save(const Item &it) { store.setValue(it.name, it.cell); }

    void reload() {
        if (width() < CW) return;
        items.clear();
        QMimeDatabase db;
        QList<QPoint> used;
        QList<Item> fresh;
        for (const QFileInfo &fi : dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot,
                                                     QDir::DirsFirst | QDir::Name)) {
            Item it{fi.absoluteFilePath(), fi.fileName(), fi.fileName(), {}, {}};
            QMimeType m = db.mimeTypeForFile(fi);
            it.icon = QIcon::fromTheme(m.iconName(), QIcon::fromTheme(m.genericIconName(),
                      QIcon::fromTheme(fi.isDir() ? "folder" : "text-x-generic")));
            if (fi.suffix() == "desktop") {
                QString n = desktopKey(it.path, "Name"), i = desktopKey(it.path, "Icon");
                if (!n.isEmpty()) it.label = n;
                if (!i.isEmpty()) it.icon = QDir::isAbsolutePath(i) ? QIcon(i) : QIcon::fromTheme(i, it.icon);
            }
            QPoint c = store.value(it.name, QPoint(-1, -1)).toPoint();
            if (c.x() < 0) { fresh << it; continue; }
            it.cell = freeCell({qMin(c.x(), cols() - 1), qMin(c.y(), rows() - 1)}, used);
            used << it.cell; items << it;
        }
        for (Item &it : fresh) {   // new files fill columns, top to bottom
            for (int n = 0; n < cols() * rows(); ++n) {
                it.cell = {n / rows(), n % rows()};
                if (!used.contains(it.cell)) break;
            }
            used << it.cell; items << it; save(it);
        }
        update();
    }

    void settings() {
        QDialog d;
        d.setWindowTitle("Desktop Icons Settings");
        QSettings s("deskicons", "settings");
        QFontComboBox family;
        family.setCurrentFont(font());
        QSpinBox size;
        size.setRange(6, 32);
        size.setValue(QFontInfo(font()).pointSize());
        QStringList names;
        for (const QString &base : QIcon::themeSearchPaths())
            for (const QString &n : QDir(base).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
                if (!desktopThemeDirs(base + '/' + n + "/index.theme").isEmpty()) names << n;
        names.removeDuplicates();
        names.sort(Qt::CaseInsensitive);
        QComboBox theme;
        theme.addItem("Follow GNOME setting", "");
        for (const QString &n : std::as_const(names)) theme.addItem(n, n);
        theme.setCurrentIndex(qMax(0, theme.findData(s.value("theme").toString())));
        QColor chosen = accent.isValid() ? accent : QColor("#e06666");
        QCheckBox custom("Use a custom color");
        custom.setChecked(accent.isValid());
        QPushButton pick(chosen.name());
        connect(&pick, &QPushButton::clicked, &d, [&] {
            QColor c = QColorDialog::getColor(chosen, &d);
            if (c.isValid()) { chosen = c; pick.setText(c.name()); custom.setChecked(true); }
        });
        QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(&buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
        connect(&buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
        QFormLayout form(&d);
        form.addRow("Font", &family);
        form.addRow("Size", &size);
        form.addRow("Icon theme", &theme);
        form.addRow("Highlight", &custom);
        form.addRow("", &pick);
        form.addRow(&buttons);
        if (d.exec() != QDialog::Accepted) return;
        QFont f = family.currentFont();
        f.setPointSize(size.value());
        s.setValue("font", f.toString());
        s.setValue("theme", theme.currentData());
        s.setValue("color", custom.isChecked() ? chosen.name() : QString());
        s.sync();
        applySettings();
        reload();
    }

    void addApps() {
        QDialog d;
        d.setWindowTitle("Add Applications");
        d.resize(420, 520);
        QLineEdit search;
        search.setPlaceholderText("Search apps…");
        QListWidget list;
        list.setIconSize({32, 32});
        list.setSelectionMode(QAbstractItemView::ExtendedSelection);
        QSet<QString> seen;   // the user's own entries override system ones
        for (const QString &root : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
            QDirIterator files(root, {"*.desktop"}, QDir::Files, QDirIterator::Subdirectories);
            while (files.hasNext()) {
                QString path = files.next(), id = QDir(root).relativeFilePath(path);
                if (seen.contains(id)) continue;
                seen << id;
                if (desktopKey(path, "Type") != "Application" || desktopKey(path, "NoDisplay") == "true"
                    || desktopKey(path, "Hidden") == "true") continue;
                QString icon = desktopKey(path, "Icon");
                auto *row = new QListWidgetItem(QDir::isAbsolutePath(icon) ? QIcon(icon)
                    : QIcon::fromTheme(icon, QIcon::fromTheme("application-x-executable")),
                    desktopKey(path, "Name"), &list);
                row->setData(Qt::UserRole, path);
            }
        }
        list.sortItems();
        connect(&search, &QLineEdit::textChanged, &d, [&](const QString &q) {
            bool first = true;
            list.clearSelection();
            for (int i = 0; i < list.count(); ++i) {
                QListWidgetItem *row = list.item(i);
                bool match = row->text().contains(q, Qt::CaseInsensitive);
                row->setHidden(!match);
                if (match && first) { list.setCurrentItem(row); first = false; }
            }
        });
        QDialogButtonBox buttons(QDialogButtonBox::Cancel);
        buttons.addButton("Add", QDialogButtonBox::AcceptRole);
        connect(&buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
        connect(&buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
        connect(&list, &QListWidget::itemDoubleClicked, &d, &QDialog::accept);
        QVBoxLayout layout(&d);
        layout.addWidget(&search);
        layout.addWidget(&list);
        layout.addWidget(&buttons);
        search.setFocus();
        if (d.exec() != QDialog::Accepted) return;
        for (QListWidgetItem *row : list.selectedItems()) {
            QString path = row->data(Qt::UserRole).toString();
            QString target = dir.filePath(QFileInfo(path).fileName());
            if (QFile::copy(path, target))
                QFile::setPermissions(target, QFile::permissions(target) | QFile::WriteOwner | QFile::ExeOwner);
        }
        reload();
    }

    void open(const Item &it) {
        if (it.name.endsWith(".desktop")) QProcess::startDetached("gio", {"launch", it.path});
        else QDesktopServices::openUrl(QUrl::fromLocalFile(it.path));
    }
    void arrange() {
        store.clear(); reload();
    }
    void trash() {
        for (const Item &it : std::as_const(items))
            if (sel.contains(it.name) && QFile::moveToTrash(it.path)) store.remove(it.name);
        sel.clear(); reload();
    }
    void rename(Item it) {
        bool ok;
        QString n = QInputDialog::getText(nullptr, "Rename", "New name:", QLineEdit::Normal, it.name, &ok);
        if (!ok || n.isEmpty() || n == it.name || n.contains('/')) return;
        if (QFileInfo::exists(dir.filePath(n)) || !dir.rename(it.name, n)) {
            QMessageBox::warning(nullptr, "Rename", "Couldn't rename to " + n); return;
        }
        store.remove(it.name); store.setValue(n, it.cell); reload();
    }

protected:
    void resizeEvent(QResizeEvent *) override { reload(); }
    void changeEvent(QEvent *e) override {
        if (e->type() == QEvent::ThemeChange) reload();
        QWidget::changeEvent(e);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        QPoint delta = dragging ? now - press : QPoint();
        for (const Item &it : std::as_const(items)) {
            bool s = sel.contains(it.name);
            QRect r = rectOf(it.cell).translated(s ? delta : QPoint());
            if (s) {
                QColor c = (accent.isValid() ? accent : palette().highlight().color()); c.setAlpha(110);
                p.setPen(Qt::NoPen); p.setBrush(c); p.drawRoundedRect(r.adjusted(4, 0, -4, 0), 8, 8);
            }
            it.icon.paint(&p, r.x() + (r.width() - ICON) / 2, r.y() + 6, ICON, ICON);
            QRect t(r.x() + 6, r.y() + ICON + 10, r.width() - 12, 2 * QFontMetrics(font()).height());
            QFontMetrics fm(font());
            QString first = it.label, second;
            if (fm.horizontalAdvance(first) > t.width()) {
                int n = first.size();
                while (n > 1 && fm.horizontalAdvance(first.left(n)) > t.width()) --n;
                int space = first.lastIndexOf(' ', n);
                if (space > 0) n = space;
                second = fm.elidedText(first.mid(n).trimmed(), Qt::ElideMiddle, t.width());
                first.truncate(n);
            }
            QString text = second.isEmpty() ? first : first + '\n' + second;
            p.setPen(QColor(0, 0, 0, 200));
            p.drawText(t.translated(1, 1), Qt::AlignHCenter | Qt::AlignTop, text);
            p.setPen(Qt::white);
            p.drawText(t, Qt::AlignHCenter | Qt::AlignTop, text);
        }
        if (banding) {
            QColor c = (accent.isValid() ? accent : palette().highlight().color());
            p.setPen(c); c.setAlpha(50); p.setBrush(c);
            p.drawRect(QRect(press, now).normalized());
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        press = now = e->position().toPoint();
        int i = at(press);
        bool ctrl = e->modifiers() & Qt::ControlModifier;
        if (i >= 0) {
            QString n = items[i].name;
            if (ctrl && sel.contains(n)) sel.remove(n);
            else { if (!ctrl && !sel.contains(n)) sel.clear(); sel.insert(n); }
        } else {
            if (!ctrl) sel.clear();
            banding = e->button() == Qt::LeftButton;
            base = sel;
        }
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!(e->buttons() & Qt::LeftButton)) return;
        now = e->position().toPoint();
        if (banding) {
            sel = base;
            for (const Item &it : std::as_const(items))
                if (QRect(press, now).normalized().intersects(rectOf(it.cell).adjusted(6, 2, -6, -2)))
                    sel.insert(it.name);
        } else if (at(press) >= 0 && (now - press).manhattanLength() > QApplication::startDragDistance())
            dragging = true;
        update();
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        if (dragging) {
            QList<QPoint> used;
            for (const Item &it : std::as_const(items))
                if (!sel.contains(it.name)) used << it.cell;
            QPoint d(qRound(double(now.x() - press.x()) / cw()), qRound(double(now.y() - press.y()) / ch()));
            for (Item &it : items)
                if (sel.contains(it.name)) {
                    QPoint w = it.cell + d;
                    it.cell = freeCell({qBound(0, w.x(), cols() - 1), qBound(0, w.y(), rows() - 1)}, used);
                    used << it.cell; save(it);
                }
        }
        dragging = banding = false;
        update();
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        int i = at(e->position().toPoint());
        if (i >= 0 && e->button() == Qt::LeftButton) open(items[i]);
    }
    void contextMenuEvent(QContextMenuEvent *e) override {
        int i = at(e->pos());
        QMenu m(this);
        if (i >= 0) {
            Item it = items[i];
            m.addAction(QIcon::fromTheme("document-open"), "Open", [=] { open(it); });
            m.addAction(QIcon::fromTheme("edit-rename"), "Rename…", [=] { rename(it); });
            m.addAction(QIcon::fromTheme("user-trash"), "Move to Trash", [=] { trash(); });
        } else {
            m.addAction(QIcon::fromTheme("list-add"), "Add Application…", [=] { addApps(); });
            m.addAction(QIcon::fromTheme("folder-new"), "New Folder", [=] {
                QString n = "New Folder";
                for (int k = 2; dir.exists(n); ++k) n = QString("New Folder %1").arg(k);
                dir.mkdir(n); reload();
            });
            m.addAction(QIcon::fromTheme("view-sort-ascending"), "Arrange Icons", [=] { arrange(); });
            m.addAction(QIcon::fromTheme("preferences-system"), "Settings…", [=] { settings(); });
            m.addAction(QIcon::fromTheme("folder-open"), "Open Desktop Folder", [=] {
                QDesktopServices::openUrl(QUrl::fromLocalFile(dir.path()));
            });
        }
        m.exec(e->globalPos());
    }

public:
    Desktop() {
        setWindowFlag(Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        dir.mkpath(".");
        watch.addPath(dir.path());
        connect(&watch, &QFileSystemWatcher::directoryChanged, this, [this] { reload(); });
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);

    QIcon::setThemeSearchPaths(QIcon::themeSearchPaths() << QDir::homePath() + "/.icons");
    QIcon::setFallbackThemeName("Adwaita");
    applySettings();

    Desktop d;
    d.winId();   // create the native window before configuring the layer
    using LS = LayerShellQt::Window;
    LS *layer = LS::get(d.windowHandle());
    layer->setLayer(LS::LayerBottom);
    layer->setAnchors(LS::Anchors(LS::AnchorTop | LS::AnchorBottom | LS::AnchorLeft | LS::AnchorRight));
    layer->setKeyboardInteractivity(LS::KeyboardInteractivityNone);
    layer->setExclusiveZone(0);   // stay clear of panels
    d.show();
    return app.exec();
}
