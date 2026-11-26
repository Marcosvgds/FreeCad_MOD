// SPDX-License-Identifier: LGPL-2.1-or-later
// Widget gallery used to develop and screenshot the Lucent style without FreeCAD.
//
//   lucent_gallery [--appearance light|dark] [--factory] [--shot file.png] [--menu]
//
// --factory loads the style through QStyleFactory (tests the plugin build) instead of
//           linking it directly.
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCommandLineParser>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QStyleFactory>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "LucentStyle.h"

static QWidget* controlsPage()
{
    auto* page = new QWidget;
    auto* grid = new QHBoxLayout(page);

    auto* left = new QVBoxLayout;
    auto* buttons = new QGroupBox(QStringLiteral("Buttons"));
    auto* bl = new QVBoxLayout(buttons);
    auto* row = new QHBoxLayout;
    auto* def = new QPushButton(QStringLiteral("Create"));
    def->setDefault(true);
    row->addWidget(def);
    row->addWidget(new QPushButton(QStringLiteral("Cancel")));
    auto* dis = new QPushButton(QStringLiteral("Disabled"));
    dis->setEnabled(false);
    row->addWidget(dis);
    bl->addLayout(row);
    auto* row2 = new QHBoxLayout;
    auto* tog = new QPushButton(QStringLiteral("Toggle"));
    tog->setCheckable(true);
    tog->setChecked(true);
    row2->addWidget(tog);
    auto* flat = new QPushButton(QStringLiteral("Flat"));
    flat->setFlat(true);
    row2->addWidget(flat);
    auto* tb = new QToolButton;
    tb->setText(QStringLiteral("…"));
    row2->addWidget(tb);
    auto* menuBtn = new QPushButton(QStringLiteral("Options"));
    auto* m = new QMenu(menuBtn);
    m->addAction(QStringLiteral("One"));
    menuBtn->setMenu(m);
    row2->addWidget(menuBtn);
    bl->addLayout(row2);
    left->addWidget(buttons);

    auto* checks = new QGroupBox(QStringLiteral("Selection"));
    checks->setCheckable(true);
    auto* cl = new QGridLayout(checks);
    auto* c1 = new QCheckBox(QStringLiteral("Solid"));
    c1->setChecked(true);
    auto* c2 = new QCheckBox(QStringLiteral("Tristate"));
    c2->setTristate(true);
    c2->setCheckState(Qt::PartiallyChecked);
    auto* c3 = new QCheckBox(QStringLiteral("Unchecked"));
    auto* r1 = new QRadioButton(QStringLiteral("Millimeters"));
    r1->setChecked(true);
    auto* r2 = new QRadioButton(QStringLiteral("Inches"));
    cl->addWidget(c1, 0, 0);
    cl->addWidget(c2, 1, 0);
    cl->addWidget(c3, 2, 0);
    cl->addWidget(r1, 0, 1);
    cl->addWidget(r2, 1, 1);
    left->addWidget(checks);

    auto* sliders = new QGroupBox(QStringLiteral("Range"));
    auto* sl = new QVBoxLayout(sliders);
    auto* s1 = new QSlider(Qt::Horizontal);
    s1->setValue(40);
    sl->addWidget(s1);
    auto* s2 = new QSlider(Qt::Horizontal);
    s2->setValue(70);
    s2->setTickPosition(QSlider::TicksBelow);
    s2->setTickInterval(10);
    sl->addWidget(s2);
    auto* pb = new QProgressBar;
    pb->setValue(62);
    sl->addWidget(pb);
    left->addWidget(sliders);
    left->addStretch();

    auto* right = new QVBoxLayout;
    auto* inputs = new QGroupBox(QStringLiteral("Parameters"));
    auto* fl = new QFormLayout(inputs);
    auto* le = new QLineEdit(QStringLiteral("Pad001"));
    fl->addRow(QStringLiteral("Name"), le);
    auto* ph = new QLineEdit;
    ph->setPlaceholderText(QStringLiteral("Placeholder"));
    fl->addRow(QStringLiteral("Comment"), ph);
    auto* combo = new QComboBox;
    combo->addItems({QStringLiteral("Dimension"), QStringLiteral("Through all"), QStringLiteral("Up to face")});
    fl->addRow(QStringLiteral("Type"), combo);
    auto* ecombo = new QComboBox;
    ecombo->setEditable(true);
    ecombo->addItems({QStringLiteral("Sketch001"), QStringLiteral("Sketch002")});
    fl->addRow(QStringLiteral("Profile"), ecombo);
    auto* dsb = new QDoubleSpinBox;
    dsb->setSuffix(QStringLiteral(" mm"));
    dsb->setValue(10.0);
    fl->addRow(QStringLiteral("Length"), dsb);
    auto* sb = new QSpinBox;
    sb->setValue(3);
    fl->addRow(QStringLiteral("Count"), sb);
    auto* dle = new QLineEdit(QStringLiteral("Disabled"));
    dle->setEnabled(false);
    fl->addRow(QStringLiteral("Read only"), dle);
    right->addWidget(inputs);

    auto* tree = new QTreeWidget;
    tree->setHeaderLabels({QStringLiteral("Label"), QStringLiteral("Value")});
    auto* doc = new QTreeWidgetItem(tree, {QStringLiteral("Unnamed"), QString()});
    auto* body = new QTreeWidgetItem(doc, {QStringLiteral("Body"), QString()});
    new QTreeWidgetItem(body, {QStringLiteral("Origin"), QString()});
    auto* sel = new QTreeWidgetItem(body, {QStringLiteral("Pad"), QStringLiteral("10 mm")});
    new QTreeWidgetItem(body, {QStringLiteral("Pocket"), QStringLiteral("5 mm")});
    new QTreeWidgetItem(body, {QStringLiteral("Fillet"), QStringLiteral("1 mm")});
    tree->expandAll();
    tree->setCurrentItem(sel);
    tree->header()->setStretchLastSection(true);
    tree->setMinimumHeight(170);
    right->addWidget(tree);

    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply);
    right->addWidget(box);

    grid->addLayout(left, 1);
    grid->addLayout(right, 1);
    return page;
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QCommandLineParser cli;
    cli.addOption({QStringLiteral("appearance"), QStringLiteral("light|dark"), QStringLiteral("mode")});
    cli.addOption({QStringLiteral("shot"), QStringLiteral("Save a screenshot and quit"), QStringLiteral("file")});
    cli.addOption({QStringLiteral("factory"), QStringLiteral("Load through QStyleFactory")});
    cli.addOption({QStringLiteral("menu"), QStringLiteral("Open the File menu before the screenshot")});
    cli.addOption({QStringLiteral("style"), QStringLiteral("Use another style (comparison)"), QStringLiteral("name")});
    cli.process(app);

    if (cli.isSet(QStringLiteral("appearance")))
        app.setProperty("lucent.appearance", cli.value(QStringLiteral("appearance")));

    if (cli.isSet(QStringLiteral("style"))) {
        QApplication::setStyle(QStyleFactory::create(cli.value(QStringLiteral("style"))));
    }
    else if (cli.isSet(QStringLiteral("factory"))) {
        QStyle* s = QStyleFactory::create(QStringLiteral("Lucent"));
        if (!s) {
            qCritical("Lucent plugin not found. Keys: %s",
                      qPrintable(QStyleFactory::keys().join(QLatin1Char(','))));
            return 2;
        }
        QApplication::setStyle(s);
    }
    else {
        QApplication::setStyle(new Lucent::LucentStyle);
    }

    QMainWindow win;
    win.setWindowTitle(QStringLiteral("Lucent gallery"));
    auto* fileMenu = win.menuBar()->addMenu(QStringLiteral("&File"));
    fileMenu->addAction(QStringLiteral("New"), QKeySequence::New);
    fileMenu->addAction(QStringLiteral("Open…"), QKeySequence::Open);
    auto* recent = fileMenu->addMenu(QStringLiteral("Open Recent"));
    recent->addAction(QStringLiteral("bracket.FCStd"));
    fileMenu->addSeparator();
    auto* chk = fileMenu->addAction(QStringLiteral("Show grid"));
    chk->setCheckable(true);
    chk->setChecked(true);
    auto* off = fileMenu->addAction(QStringLiteral("Disabled item"));
    off->setEnabled(false);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("Quit"), QKeySequence::Quit);
    win.menuBar()->addMenu(QStringLiteral("&Edit"));
    win.menuBar()->addMenu(QStringLiteral("&View"));
    win.menuBar()->addMenu(QStringLiteral("&Help"));

    auto* toolbar = win.addToolBar(QStringLiteral("Main"));
    const QStyle* st = app.style();
    toolbar->addAction(st->standardIcon(QStyle::SP_FileIcon), QStringLiteral("New"));
    toolbar->addAction(st->standardIcon(QStyle::SP_DirOpenIcon), QStringLiteral("Open"));
    toolbar->addAction(st->standardIcon(QStyle::SP_DialogSaveButton), QStringLiteral("Save"));
    toolbar->addSeparator();
    auto* toggled = toolbar->addAction(st->standardIcon(QStyle::SP_FileDialogDetailedView), QStringLiteral("Grid"));
    toggled->setCheckable(true);
    toggled->setChecked(true);
    toolbar->addAction(st->standardIcon(QStyle::SP_BrowserReload), QStringLiteral("Refresh"));

    auto* tabs = new QTabWidget;
    tabs->addTab(controlsPage(), QStringLiteral("Controls"));
    tabs->addTab(new QWidget, QStringLiteral("Model"));
    tabs->addTab(new QWidget, QStringLiteral("Tasks"));

    auto* central = new QWidget;
    auto* v = new QVBoxLayout(central);
    v->addWidget(tabs);
    auto* docTabs = new QTabBar;
    docTabs->setDocumentMode(true);
    docTabs->setTabsClosable(true);
    docTabs->addTab(QStringLiteral("Start"));
    docTabs->addTab(QStringLiteral("Bracket : 1"));
    docTabs->addTab(QStringLiteral("Assembly : 1"));
    docTabs->setCurrentIndex(1);
    v->addWidget(docTabs);
    win.setCentralWidget(central);
    win.statusBar()->showMessage(QStringLiteral("Preselected: Body.Pad.Face6"));
    win.resize(980, 700);
    win.show();

    if (cli.isSet(QStringLiteral("shot"))) {
        const QString file = cli.value(QStringLiteral("shot"));
        const bool openMenu = cli.isSet(QStringLiteral("menu"));
        if (openMenu) {
            QTimer::singleShot(400, [&]() {
                fileMenu->popup(win.mapToGlobal(QPoint(10, win.menuBar()->height())));
                fileMenu->setActiveAction(fileMenu->actions().at(1));
            });
        }
        QTimer::singleShot(1000, [&, file, openMenu]() {
            QPixmap shot = win.grab();
            if (openMenu) {
                QPainter p(&shot);
                const QPoint pos = win.mapFromGlobal(fileMenu->pos());
                p.drawPixmap(pos, fileMenu->grab());
            }
            shot.save(file);
            app.quit();
        });
    }
    return app.exec();
}
