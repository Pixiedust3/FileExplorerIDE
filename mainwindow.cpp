#include "mainwindow.h"
#include "EditorTab.h"
#include "QuickOpenDialog.h"
#include "TerminalPanel.h"
#include "Theme.h"
#include <QAction>
#include <QCloseEvent>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QSettings>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>

namespace {
const QString kRecentFilesKey = QStringLiteral("recent/files");
const QString kRecentFoldersKey = QStringLiteral("recent/folders");
constexpr int kMaxRecentEntries = 10;

QStringList loadRecent(const QString &key)
{
    return QSettings().value(key).toStringList();
}

void storeRecent(const QString &key, const QStringList &list)
{
    QSettings().setValue(key, list);
}

bool hasLocalFilePaths(const QMimeData *mimeData)
{
    if (!mimeData || !mimeData->hasUrls())
        return false;

    const auto urls = mimeData->urls();
    for (const QUrl &url : urls) {
        if (url.isLocalFile())
            return true;
    }
    return false;
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , explorer(this)
{
    buildLayout();
    buildMenus();

    explorer.clearView(treeView);

    setWindowTitle("FileExplorer IDE");
    resize(1249, 757);

    restoreSettings();
}

MainWindow::~MainWindow() = default;

void MainWindow::restoreSettings()
{
    QSettings settings;

    const QByteArray geometry = settings.value(QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);

    const QByteArray state = settings.value(QStringLiteral("window/state")).toByteArray();
    if (!state.isEmpty())
        restoreState(state);

    const QVariantList sizes = settings.value(QStringLiteral("window/splitter")).toList();
    if (sizes.size() == 2)
        splitter->setSizes({sizes.at(0).toInt(), sizes.at(1).toInt()});
}

void MainWindow::saveSettings()
{
    QSettings settings;

    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/state"), saveState());

    QVariantList sizes;
    const auto current = splitter->sizes();
    for (int size : current)
        sizes << size;
    settings.setValue(QStringLiteral("window/splitter"), sizes);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveSettings();
    QMainWindow::closeEvent(event);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (hasLocalFilePaths(event->mimeData()))
        event->acceptProposedAction();
}

void MainWindow::dragMoveEvent(QDragMoveEvent *event)
{
    if (hasLocalFilePaths(event->mimeData()))
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    if (!hasLocalFilePaths(event->mimeData()))
        return;

    QString folder;
    QStringList files;

    const auto urls = event->mimeData()->urls();
    for (const QUrl &url : urls) {
        if (!url.isLocalFile())
            continue;

        const QString path = url.toLocalFile();
        if (folder.isEmpty() && QFileInfo(path).isDir())
            folder = path;
        else if (QFileInfo(path).isFile())
            files << path;
    }

    if (!folder.isEmpty())
        openFolder(folder);

    int opened = 0;
    for (const QString &path : files) {
        if (opened >= 10)
            break;
        openFile(path);
        ++opened;
    }

    event->acceptProposedAction();
}

void MainWindow::buildLayout()
{
    openFolderAction = new QAction(style()->standardIcon(QStyle::SP_DirOpenIcon),
                                   tr("Open &Folder"), this);
    openFolderAction->setObjectName("openFolderAction");
    openFolderAction->setShortcut(QKeySequence(tr("Ctrl+Shift+O")));
    connect(openFolderAction, &QAction::triggered,
            this, &MainWindow::onOpenFolderTriggered);

    closeFolderAction = new QAction(tr("Close F&older"), this);
    closeFolderAction->setObjectName("closeFolderAction");
    closeFolderAction->setEnabled(false);
    connect(closeFolderAction, &QAction::triggered, this, &MainWindow::closeFolder);

    const QString openFolderShortcut =
        openFolderAction->shortcut().toString(QKeySequence::NativeText);

    // --- Left: file tree in a dock ---
    filesDock = new QDockWidget(tr("Files"), this);
    filesDock->setObjectName("filesDock");

    treeStack = new QStackedWidget(filesDock);

    QWidget *hintPage = new QWidget(treeStack);
    QVBoxLayout *hintLayout = new QVBoxLayout(hintPage);
    hintLayout->addStretch();

    QLabel *hintTitle = new QLabel(tr("No folder open"), hintPage);
    hintTitle->setObjectName("hintTitle");
    hintTitle->setAlignment(Qt::AlignCenter);

    QLabel *hintSub = new QLabel(tr("File  →  Open Folder\n%1").arg(openFolderShortcut),
                                  hintPage);
    hintSub->setObjectName("hintSub");
    hintSub->setAlignment(Qt::AlignCenter);

    hintLayout->addWidget(hintTitle);
    hintLayout->addWidget(hintSub);
    hintLayout->addStretch();

    hintPage->setStyleSheet(QStringLiteral(
        "QWidget { background-color: %1; }"
        "QLabel#hintTitle { color: %2; font-size: 15px; font-weight: bold; background: transparent; }"
        "QLabel#hintSub { color: %3; font-size: 12px; background: transparent; }")
        .arg(Theme::background, Theme::text, Theme::color1));

    treeView = new QTreeView(treeStack);

    treeStack->addWidget(hintPage);
    treeStack->addWidget(treeView);
    treeStack->setCurrentIndex(0);

    filesDock->setWidget(treeStack);
    addDockWidget(Qt::LeftDockWidgetArea, filesDock);
    filesDock->setMinimumWidth(180);
    filesDock->setMaximumWidth(420);

    // --- Central: tabs stacked over the terminal ---
    tabWidget = new QTabWidget(this);
    tabWidget->setObjectName("tabWidget");
    tabWidget->setTabsClosable(true);
    tabWidget->setMovable(true);
    connect(tabWidget, &QTabWidget::tabCloseRequested, this, &MainWindow::onCloseTabRequested);
    connect(tabWidget, &QTabWidget::currentChanged,    this, &MainWindow::onCurrentTabChanged);
    connect(treeView, &QTreeView::doubleClicked,       this, &MainWindow::onFileDoubleClicked);

    terminalPane = new TerminalPanel(this);
    terminalPane->setObjectName("terminalPane");
    terminalPane->startShell(QDir::homePath());

    connect(terminalPane, &TerminalPanel::statusMessage, this,
            [this](const QString &msg, int ms) { statusBar()->showMessage(msg, ms); });

    splitter = new QSplitter(Qt::Vertical, this);
    splitter->setObjectName("splitter");
    splitter->addWidget(tabWidget);
    splitter->addWidget(terminalPane);
    splitter->setStretchFactor(0, 3);   // tabs get 3/4 of resize
    splitter->setStretchFactor(1, 1);   // terminal gets 1/4
    splitter->setSizes({540, 190});

    setCentralWidget(splitter);

    setAcceptDrops(true);

    QToolBar *toolbar = addToolBar(tr("Main"));
    toolbar->setObjectName("mainToolbar");
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar->addAction(openFolderAction);

    statusBar()->showMessage(
        tr("No folder open — File → Open Folder (%1)").arg(openFolderShortcut));
}

void MainWindow::buildMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));

    QAction *newFile = fileMenu->addAction(tr("&New File"));
    newFile->setShortcut(QKeySequence(tr("Ctrl+N")));
    connect(newFile, &QAction::triggered, this, &MainWindow::onNewFileTriggered);

    QAction *openFile = fileMenu->addAction(tr("&Open File"));
    openFile->setShortcut(QKeySequence(tr("Ctrl+O")));
    connect(openFile, &QAction::triggered, this, &MainWindow::onOpenFileTriggered);

    QAction *quickOpen = fileMenu->addAction(tr("&Quick Open"));
    quickOpen->setObjectName("quickOpenAction");
    quickOpen->setShortcut(QKeySequence(tr("Ctrl+P")));
    connect(quickOpen, &QAction::triggered, this, &MainWindow::quickOpen);


    fileMenu->addAction(openFolderAction);
    fileMenu->addAction(closeFolderAction);

    recentFilesMenu = fileMenu->addMenu(tr("Recent &Files"));
    recentFilesMenu->setObjectName("recentFilesMenu");
    recentFoldersMenu = fileMenu->addMenu(tr("Recent &Folders"));
    recentFoldersMenu->setObjectName("recentFoldersMenu");

    fileMenu->addSeparator();

    QAction *save = fileMenu->addAction(tr("&Save"));
    save->setShortcut(QKeySequence::Save);          // Ctrl+S
    connect(save, &QAction::triggered, this, &MainWindow::onSaveTriggered);

    QAction *saveAs = fileMenu->addAction(tr("Save &As"));
    saveAs->setShortcut(QKeySequence(tr("Ctrl+Shift+S")));
    connect(saveAs, &QAction::triggered, this, &MainWindow::onSaveAsTriggered);

    fileMenu->addSeparator();

    QAction *quit = fileMenu->addAction(tr("&Quit"));
    quit->setShortcut(QKeySequence::Quit);          // Ctrl+Q
    connect(quit, &QAction::triggered, this, &QWidget::close);

    // --- View menu: toggles the file tree dock ---
    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->addAction(filesDock->toggleViewAction());

    rebuildRecentMenus();
}

void MainWindow::scheduleRecentMenuRebuild()
{
    QTimer::singleShot(0, this, &MainWindow::rebuildRecentMenus);
}

void MainWindow::rebuildRecentMenus()
{
    const QStringList files = loadRecent(kRecentFilesKey);
    recentFilesMenu->clear();
    for (const QString &path : files) {
        QAction *action = recentFilesMenu->addAction(path);
        connect(action, &QAction::triggered, this, [this, path]() { openFile(path); });
    }
    if (!files.isEmpty()) {
        recentFilesMenu->addSeparator();
        QAction *clear = recentFilesMenu->addAction(tr("Clear"));
        connect(clear, &QAction::triggered, this, [this]() {
            storeRecent(kRecentFilesKey, {});
            scheduleRecentMenuRebuild();
        });
    }
    recentFilesMenu->setEnabled(!files.isEmpty());

    const QStringList folders = loadRecent(kRecentFoldersKey);
    recentFoldersMenu->clear();
    for (const QString &path : folders) {
        QAction *action = recentFoldersMenu->addAction(path);
        connect(action, &QAction::triggered, this, [this, path]() { openFolder(path); });
    }
    if (!folders.isEmpty()) {
        recentFoldersMenu->addSeparator();
        QAction *clear = recentFoldersMenu->addAction(tr("Clear"));
        connect(clear, &QAction::triggered, this, [this]() {
            storeRecent(kRecentFoldersKey, {});
            scheduleRecentMenuRebuild();
        });
    }
    recentFoldersMenu->setEnabled(!folders.isEmpty());
}

void MainWindow::rememberFile(const QString &path)
{
    if (path.isEmpty())
        return;

    QStringList list = loadRecent(kRecentFilesKey);
    list.removeAll(path);
    list.prepend(path);
    while (list.size() > kMaxRecentEntries)
        list.removeLast();

    storeRecent(kRecentFilesKey, list);
    scheduleRecentMenuRebuild();
}

void MainWindow::rememberFolder(const QString &path)
{
    if (path.isEmpty())
        return;

    QStringList list = loadRecent(kRecentFoldersKey);
    list.removeAll(path);
    list.prepend(path);
    while (list.size() > kMaxRecentEntries)
        list.removeLast();

    storeRecent(kRecentFoldersKey, list);
    scheduleRecentMenuRebuild();
}

void MainWindow::openFolder(const QString &path)
{
    if (path.isEmpty())
        return;

    explorer.setupDirectoryView(treeView, path);
    treeStack->setCurrentIndex(1);
    currentFolder = path;
    closeFolderAction->setEnabled(true);
    terminalPane->setWorkingDirectory(path);
    rememberFolder(path);
    statusBar()->showMessage(tr("Opened %1").arg(path), 3000);
}

void MainWindow::closeFolder()
{
    if (currentFolder.isEmpty())
        return;

    currentFolder.clear();
    closeFolderAction->setEnabled(false);
    explorer.clearView(treeView);
    treeStack->setCurrentIndex(0);
    statusBar()->showMessage(tr("Folder closed"), 3000);
}

void MainWindow::onOpenFolderTriggered()
{
    const QString directory = QFileDialog::getExistingDirectory(
        this, tr("Open Folder"), QDir::homePath());
    openFolder(directory);
}

EditorTab *MainWindow::currentTab() const
{
    return qobject_cast<EditorTab *>(tabWidget->currentWidget());
}

void MainWindow::updateWindowTitle()
{
    if (auto *tab = currentTab())
        setWindowTitle(tr("%1 — FileExplorer IDE").arg(tab->displayName()));
    else
        setWindowTitle(tr("FileExplorer IDE"));
}

void MainWindow::openFile(const QString &path)
{
    // Already open? Focus it instead of duplicating.
    for (int i = 0; i < tabWidget->count(); ++i) {
        auto *tab = qobject_cast<EditorTab *>(tabWidget->widget(i));
        if (tab && tab->filePath() == path) {
            tabWidget->setCurrentIndex(i);
            rememberFile(path);
            return;
        }
    }

    auto *tab = new EditorTab(this);
    if (!tab->load(path)) {
        delete tab;
        return;
    }

    connect(tab, &EditorTab::titleChanged, this, &MainWindow::refreshTabTitle);
    connect(tab, &EditorTab::statusMessage, this,
            [this](const QString &msg, int ms) { statusBar()->showMessage(msg, ms); });

    const int index = tabWidget->addTab(tab, tab->displayName());
    tabWidget->setTabToolTip(index, path);
    tabWidget->setCurrentIndex(index);
    rememberFile(path);
    statusBar()->showMessage(tr("Opened %1").arg(path), 3000);
}

void MainWindow::refreshTabTitle(EditorTab *tab)
{
    const int index = tabWidget->indexOf(tab);
    if (index < 0)
        return;

    tabWidget->setTabText(index, tab->displayName());
    tabWidget->setTabToolTip(index, tab->filePath());

    if (tab == currentTab())
        updateWindowTitle();
}

void MainWindow::onCurrentTabChanged(int index)
{
    Q_UNUSED(index)
    updateWindowTitle();
}

void MainWindow::onNewFileTriggered()
{
    auto *tab = new EditorTab(this);
    connect(tab, &EditorTab::titleChanged, this, &MainWindow::refreshTabTitle);
    connect(tab, &EditorTab::statusMessage, this,
            [this](const QString &msg, int ms) { statusBar()->showMessage(msg, ms); });

    const int index = tabWidget->addTab(tab, tab->displayName());
    tabWidget->setCurrentIndex(index);
    tab->setFocus();
}

void MainWindow::onOpenFileTriggered()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open File"), QDir::homePath());
    if (path.isEmpty())
        return;

    openFile(path);
}

void MainWindow::quickOpen()
{
    if (currentFolder.isEmpty()) {
        statusBar()->showMessage(tr("Open a folder before searching files"), 3000);
        return;
    }

    QuickOpenDialog dialog(currentFolder, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const QString path = dialog.selectedPath();
    if (!path.isEmpty())
        openFile(path);
}

void MainWindow::onSaveTriggered()
{
    if (auto *tab = currentTab()) {
        if (tab->save())
            rememberFile(tab->filePath());
    } else
        statusBar()->showMessage(tr("No file open"), 3000);
}

void MainWindow::onSaveAsTriggered()
{
    if (auto *tab = currentTab()) {
        if (tab->saveAs())
            rememberFile(tab->filePath());
    } else
        statusBar()->showMessage(tr("No file open"), 3000);
}

void MainWindow::onCloseTabRequested(int index)
{
    auto *tab = qobject_cast<EditorTab *>(tabWidget->widget(index));
    if (!tab)
        return;

    if (tab->isDirty()) {
        const auto choice = QMessageBox::warning(
            this, tr("Unsaved changes"),
            tr("Save changes to %1?").arg(tab->displayName()),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

        if (choice == QMessageBox::Cancel)
            return;
        if (choice == QMessageBox::Save && !tab->save())
            return;
        if (choice == QMessageBox::Save)
            rememberFile(tab->filePath());
    }

    tabWidget->removeTab(index);
    tab->deleteLater();
}

void MainWindow::onFileDoubleClicked(const QModelIndex &index)
{
    auto *model = qobject_cast<QFileSystemModel *>(treeView->model());
    if (!model || !index.isValid() || model->isDir(index))
        return;

    openFile(model->filePath(index));
}
