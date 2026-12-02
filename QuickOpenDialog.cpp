#include "QuickOpenDialog.h"

#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPair>
#include <QSet>
#include <QVBoxLayout>
#include <QVector>

#include <algorithm>

namespace {
constexpr int kMaxResults = 80;
constexpr int kMaxIndexedFiles = 20000;
constexpr int kMaxDepth = 24;

int scorePath(const QString &path, const QString &queryLower)
{
    const QString lower = path.toLower();
    const int index = lower.indexOf(queryLower);

    if (index >= 0) {
        int score = 10000 - index;
        const QString name = lower.mid(lower.lastIndexOf(QChar('/')) + 1);
        if (name.startsWith(queryLower))
            score += 5000;
        else if (name.contains(queryLower))
            score += 2500;
        score += qMax(0, 300 - path.size());
        return score;
    }

    int position = 0;
    int last = -1;
    int gaps = 0;
    for (const QChar &candidate : queryLower) {
        const int found = lower.indexOf(candidate, position);
        if (found < 0)
            return -1;
        if (last >= 0)
            gaps += found - last - 1;
        last = found;
        position = found + 1;
    }
    return 500 - gaps;
}
}

QuickOpenDialog::QuickOpenDialog(const QString &rootPath, QWidget *parent)
    : QDialog(parent)
    , filter_(new QLineEdit(this))
    , results_(new QListWidget(this))
    , rootPath_(rootPath)
{
    setWindowTitle(tr("Go to File"));
    setObjectName("quickOpenDialog");
    resize(620, 440);

    const QString rootName = QDir(rootPath).dirName();

    filter_->setObjectName("quickOpenFilter");
    filter_->setPlaceholderText(tr("Type to search files in %1").arg(rootName));

    results_->setObjectName("quickOpenResults");
    results_->setSelectionMode(QAbstractItemView::SingleSelection);
    results_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);

    QLabel *hint = new QLabel(tr("Enter opens · Esc closes · ↑ ↓ to navigate"), this);
    hint->setObjectName("quickOpenHint");
    hint->setAlignment(Qt::AlignCenter);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(filter_);
    layout->addWidget(results_, 1);
    layout->addWidget(hint);

    setStyleSheet(QStringLiteral(
        "QDialog { background-color: %1; }"
        "QLineEdit { background-color: %2; color: %3; border: 1px solid %4;"
        " padding: 6px; font-size: 13px; }"
        "QListWidget { background-color: %2; color: %3; border: 1px solid %4;"
        " outline: none; font-size: 13px; }"
        "QListWidget::item { padding: 3px; }"
        "QListWidget::item:selected { background-color: %5; color: %6; }"
        "QLabel#quickOpenHint { color: %4; background: transparent; font-size: 11px; }")
        .arg(QStringLiteral("#090A0C"), QStringLiteral("#12151B"), QStringLiteral("#E1D2B7"),
             QStringLiteral("#3A3630"), QStringLiteral("#2A4A6B"),
             QStringLiteral("#E1D2B7")));

    indexDirectory(rootPath, 0);
    allFiles_.sort();

    filter_->installEventFilter(this);
    connect(filter_, &QLineEdit::textChanged, this, &QuickOpenDialog::applyFilter);
    connect(results_, &QListWidget::itemActivated, this,
            [this](QListWidgetItem *) { activateSelection(); });

    applyFilter(QString());
    filter_->setFocus();
}

void QuickOpenDialog::indexDirectory(const QString &path, int depth)
{
    if (depth > kMaxDepth || allFiles_.size() >= kMaxIndexedFiles)
        return;

    static const QSet<QString> ignored = {
        QStringLiteral("build"), QStringLiteral("node_modules"),
        QStringLiteral("__pycache__"), QStringLiteral("dist"),
        QStringLiteral("target"), QStringLiteral("venv")
    };

    const QFileInfoList entries = QDir(path).entryInfoList(
        QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name);

    for (const QFileInfo &info : entries) {
        if (allFiles_.size() >= kMaxIndexedFiles)
            return;

        const QString name = info.fileName();
        if (name.startsWith(QChar('.')))
            continue;

        if (info.isDir()) {
            if (ignored.contains(name))
                continue;
            indexDirectory(info.absoluteFilePath(), depth + 1);
        } else {
            allFiles_.append(info.absoluteFilePath());
        }
    }
}

void QuickOpenDialog::applyFilter(const QString &text)
{
    results_->clear();

    const QString query = text.trimmed().toLower();
    QVector<QPair<int, QString>> matches;

    if (query.isEmpty()) {
        for (const QString &path : allFiles_) {
            if (matches.size() >= kMaxResults)
                break;
            matches.append(qMakePair(0, path));
        }
    } else {
        for (const QString &path : allFiles_) {
            const int score = scorePath(path, query);
            if (score >= 0)
                matches.append(qMakePair(score, path));
        }

        std::sort(matches.begin(), matches.end(),
                  [](const QPair<int, QString> &left, const QPair<int, QString> &right) {
                      if (left.first != right.first)
                          return left.first > right.first;
                      return left.second.size() < right.second.size();
                  });

        while (matches.size() > kMaxResults)
            matches.removeLast();
    }

    const QDir root(rootPath_);
    for (const QPair<int, QString> &match : matches) {
        auto *item = new QListWidgetItem(root.relativeFilePath(match.second));
        item->setData(Qt::UserRole, match.second);
        item->setToolTip(match.second);
        results_->addItem(item);
    }

    if (results_->count() > 0)
        results_->setCurrentRow(0);
}

QString QuickOpenDialog::selectedPath() const
{
    const QListWidgetItem *item = results_->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

void QuickOpenDialog::activateSelection()
{
    if (results_->currentRow() >= 0)
        accept();
}

void QuickOpenDialog::moveSelection(int delta)
{
    const int count = results_->count();
    if (count <= 0)
        return;

    const int current = qMax(0, results_->currentRow());
    results_->setCurrentRow(qBound(0, current + delta, count - 1));
}

bool QuickOpenDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == filter_ && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        switch (keyEvent->key()) {
        case Qt::Key_Down:
            moveSelection(1);
            return true;
        case Qt::Key_Up:
            moveSelection(-1);
            return true;
        case Qt::Key_PageDown:
            moveSelection(10);
            return true;
        case Qt::Key_PageUp:
            moveSelection(-10);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            activateSelection();
            return true;
        case Qt::Key_Escape:
            reject();
            return true;
        case Qt::Key_Tab:
            results_->setFocus();
            return true;
        default:
            break;
        }
    }

    return QDialog::eventFilter(watched, event);
}

void QuickOpenDialog::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        reject();
        return;
    }

    QDialog::keyPressEvent(event);
}
