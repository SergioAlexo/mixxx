#pragma once

#include <QBasicTimer>
#include <QModelIndex>
#include <QPersistentModelIndex>
#include <QTreeView>
#include <QUrl>

#include "library/library_decl.h"
#include "widget/wbasewidget.h"

class LibraryFeature;
class QPoint;

class WLibrarySidebar : public QTreeView, public WBaseWidget {
    Q_OBJECT
  public:
    explicit WLibrarySidebar(QWidget* parent = nullptr);

    /// Where dragged folders, playlists or crates are going to be dropped
    struct DropPosition {
        /// The item that receives the drop
        QPersistentModelIndex destination;
        /// If valid, the items are dropped next to this item and a line is
        /// shown at its upper or lower edge. Otherwise they are dropped onto
        /// the destination.
        QPersistentModelIndex lineItem;
        bool lineBelow = false;
        /// The line is indented like this item to indicate the level
        QPersistentModelIndex levelItem;

        bool operator==(const DropPosition&) const = default;
    };
    DropPosition dropPositionAt(const QPoint& pos) const;

    void contextMenuEvent(QContextMenuEvent* pEvent) override;
    void dragMoveEvent(QDragMoveEvent* pEvent) override;
    void dragEnterEvent(QDragEnterEvent* pEvent) override;
    void dragLeaveEvent(QDragLeaveEvent* pEvent) override;
    void dropEvent(QDropEvent* pEvent) override;
    void keyPressEvent(QKeyEvent* pEvent) override;
    void mousePressEvent(QMouseEvent* pEvent) override;
    void mouseMoveEvent(QMouseEvent* pEvent) override;
    void mouseReleaseEvent(QMouseEvent* pEvent) override;
    void mouseDoubleClickEvent(QMouseEvent* pEvent) override;
    void focusInEvent(QFocusEvent* pEvent) override;
    void timerEvent(QTimerEvent* pEvent) override;
    void paintEvent(QPaintEvent* pEvent) override;
    void scrollContentsBy(int dx, int dy) override;
    void toggleSelectedItem();
    void renameSelectedItem();
    bool isLeafNodeSelected();
    bool isChildIndexSelected(const QModelIndex& index);
    void setChildIndexExpanded(const QModelIndex& index, bool expand);
    bool isChildIndexExpanded(const QModelIndex& index);
    bool isFeatureRootIndexSelected(LibraryFeature* pFeature);
    bool isIndexInMultiSelection(const QModelIndex& index);
    /// The selected folders, playlists and crates, see SidebarModel::movableUrls()
    QList<QUrl> selectedUrls() const;
    int scrollPosition() const;
    void restoreScrollPosition(int position);

  public slots:
    void selectIndex(const QModelIndex& index, bool scrollToIndex = true);
    void selectChildIndex(const QModelIndex&, bool selectItem = true);
    void slotSetFont(const QFont& font);
    void slotSetExpandOnHoverDelay(int delay);

  signals:
    void rightClicked(const QPoint&, const QModelIndex&);
    void renameItem(const QModelIndex&);
    void deleteItem(const QModelIndex&);
    FocusWidget setLibraryFocus(FocusWidget newFocus,
            Qt::FocusReason focusReason = Qt::OtherFocusReason);

  protected:
    bool event(QEvent* pEvent) override;

  private:
    void focusSelectedIndex();
    QModelIndex selectedIndex();
    bool hasMultiSelection() const;
    /// Shift selects a range, Ctrl (macOS: Cmd) toggles a single item. Neither
    /// of them activates the clicked item.
    bool handleMultiSelectionClick(QMouseEvent* pEvent);
    void selectRange(const QModelIndex& from, const QModelIndex& to);

    void toggleDragHoverPropertyAndUpdateStyle(bool enabled);
    void resetHoverIndexAndDragMoveResult();
    void setDropPosition(const DropPosition& dropPosition);

    QBasicTimer m_expandTimer;
    int m_hoverExpandDelay;
    QModelIndex m_hoverIndex;
    DropPosition m_dropPosition;
    bool m_lastDragMoveAccepted;
    bool m_draggingSidebarItem;
    bool m_multiSelectionClick;
    QPersistentModelIndex m_selectionAnchor;
};
