#ifndef QUICKOPENDIALOG_H
#define QUICKOPENDIALOG_H

#include <QDialog>
#include <QStringList>

class QKeyEvent;
class QLineEdit;
class QListWidget;
class QListWidgetItem;

class QuickOpenDialog : public QDialog
{
    Q_OBJECT

public:
    explicit QuickOpenDialog(const QString &rootPath, QWidget *parent = nullptr);

    QString selectedPath() const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void applyFilter(const QString &text);

private:
    void indexDirectory(const QString &path, int depth);
    void activateSelection();
    void moveSelection(int delta);

    QLineEdit *filter_;
    QListWidget *results_;
    QStringList allFiles_;
    QString rootPath_;
};

#endif // QUICKOPENDIALOG_H
