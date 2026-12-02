#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QModelIndex>
#include "FileExplorer.h"

class QDockWidget;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QMenu;
class QSplitter;
class QStackedWidget;
class QTabWidget;
class QTreeView;
class TerminalPanel;
class  EditorTab;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void openFolder(const QString &path);
    void openFile(const QString &path);
    void closeFolder();
    void quickOpen();

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void buildLayout();
    void buildMenus();
    void restoreSettings();
    void saveSettings();
    void rebuildRecentMenus();
    void scheduleRecentMenuRebuild();
    void rememberFile(const QString &path);
    void rememberFolder(const QString &path);

    EditorTab *currentTab() const;
    void refreshTabTitle(EditorTab *tab);
    void updateWindowTitle();
    FileExplorer explorer;
    QString currentFolder;

    QAction *openFolderAction = nullptr;
    QAction *closeFolderAction = nullptr;
    QMenu        *recentFilesMenu   = nullptr;
    QMenu        *recentFoldersMenu = nullptr;
    QDockWidget    *filesDock    = nullptr;
    QTreeView      *treeView     = nullptr;
    QStackedWidget *treeStack    = nullptr;
    QTabWidget     *tabWidget    = nullptr;
    TerminalPanel  *terminalPane = nullptr;
    QSplitter      *splitter     = nullptr;

private slots:
    void onOpenFolderTriggered();
    void onNewFileTriggered();
    void onOpenFileTriggered();
    void onSaveTriggered();
    void onSaveAsTriggered();
    void onCloseTabRequested(int index);
    void onCurrentTabChanged(int index);
    void onFileDoubleClicked(const QModelIndex &index);


};
#endif // MAINWINDOW_H
