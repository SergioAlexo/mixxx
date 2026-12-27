#include "widget/wlibrarysidebar.h"

#include <QHeaderView>
#include <QPainter>
#include <QScrollBar>
#include <QUrl>
#include <QtDebug>

#include "library/library_prefs.h"
#include "library/sidebarmodel.h"
#include "moc_wlibrarysidebar.cpp"
#include "util/defs.h"
#include "util/dnd.h"

WLibrarySidebar::WLibrarySidebar(QWidget* parent)
        : QTreeView(parent),
          WBaseWidget(this),
          m_hoverExpandDelay(mixxx::library::prefs::kSidebarHoverExpandDelayDefault),
          m_lastDragMoveAccepted(false),
          m_draggingSidebarItem(false),
          m_multiSelectionClick(false) {
    qRegisterMetaType<FocusWidget>("FocusWidget");
    //Set some properties
    setHeaderHidden(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    //Drag and drop setup
    setDragDropMode(QAbstractItemView::DragDrop);
    setDropIndicatorShown(true);
    setAcceptDrops(true);
    setAutoScroll(true);
    setAttribute(Qt::WA_MacShowFocusRect, false);
    header()->setStretchLastSection(false);
    header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    header()->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
}

void WLibrarySidebar::contextMenuEvent(QContextMenuEvent* pEvent) {
    // if (pEvent->state() & Qt::RightButton) { //Dis shiz don werk on windowze
    QModelIndex clickedIndex = indexAt(pEvent->pos());
    if (!clickedIndex.isValid()) {
        return;
    }
    // Use this instead of setCurrentIndex() to keep current selection
    selectionModel()->setCurrentIndex(clickedIndex, QItemSelectionModel::NoUpdate);
    pEvent->accept();
    emit rightClicked(pEvent->globalPos(), clickedIndex);
    //}
}

/// Drag enter event, happens when a dragged item enters the track sources view
void WLibrarySidebar::dragEnterEvent(QDragEnterEvent* pEvent) {
    qDebug() << "WLibrarySidebar::dragEnterEvent" << pEvent->mimeData()->formats();
    resetHoverIndexAndDragMoveResult();
    if (pEvent->mimeData()->hasUrls()) {
        // We don't have a way to ask the LibraryFeatures whether to accept a
        // drag so for now we accept all drags. Since almost every
        // LibraryFeature accepts all files in the drop and accepts playlist
        // drops we default to those flags to DragAndDropHelper.
        // FIXME Unless the cursor is steady after entering the sidebar (which
        // is veryhard to achieve for humans) QDragEnterEvent is followed by one
        // or more QDragMoveEvent, so don't check here at all and rely on dragMove?
        if (pEvent->source() == this ||
                DragAndDropHelper::urlsContainSupportedTrackFiles(
                        pEvent->mimeData()->urls(), true)) {
            pEvent->acceptProposedAction();
            return;
        }
    }
    pEvent->ignore();
    // QTreeView::dragEnterEvent(pEvent);
}

/// Drag leave event, happens when leaving and when the drag is aborted, eg. with Esc.
/// We override this only to reset the drag hover property.
void WLibrarySidebar::dragLeaveEvent(QDragLeaveEvent* pEvent) {
    // qDebug() << "WLibrarySidebar::dragLeaveEvent";
    toggleDragHoverPropertyAndUpdateStyle(false);
    resetHoverIndexAndDragMoveResult();

    QTreeView::dragLeaveEvent(pEvent);
}

/// Drag move event, happens when a dragged item hovers over the track sources view...
void WLibrarySidebar::dragMoveEvent(QDragMoveEvent* pEvent) {
    // qDebug() << "WLibrarySidebar::dragMoveEvent" << pEvent->mimeData()->formats();
    const QPoint pos = pEvent->position().toPoint();
    const QModelIndex index = indexAt(pos);
    m_draggingSidebarItem = SidebarModel::containsMovableUrls(pEvent->mimeData());
    // Tracks are always dropped onto an item
    DropPosition dropPosition;
    dropPosition.destination = index;
    if (m_draggingSidebarItem) {
        dropPosition = dropPositionAt(pos);
    }
    // Either highlight the item or show a line
    toggleDragHoverPropertyAndUpdateStyle(!dropPosition.lineItem.isValid());

    if (m_hoverIndex == index && m_dropPosition == dropPosition) {
        m_lastDragMoveAccepted ? pEvent->acceptProposedAction() : pEvent->ignore();
        return;
    }

    m_hoverIndex = index;
    setDropPosition(DropPosition());

    m_expandTimer.stop();
    if (m_hoverExpandDelay >= 0 && !dropPosition.lineItem.isValid()) {
        // Timeout of < 0 disables auto-expand
        m_expandTimer.start(m_hoverExpandDelay, this);
    }

    // This has to be here instead of after, otherwise all drags will be
    // rejected -- rryan 3/2011
    QTreeView::dragMoveEvent(pEvent);
    if (!pEvent->mimeData()->hasUrls()) {
        pEvent->ignore();
        m_lastDragMoveAccepted = false;
        return;
    }

    const QList<QUrl> urls = pEvent->mimeData()->urls();
    SidebarModel* pSidebarModel = qobject_cast<SidebarModel*>(model());
    VERIFY_OR_DEBUG_ASSERT(pSidebarModel) {
        m_lastDragMoveAccepted = false;
        pEvent->ignore();
        return;
    }
    if (pSidebarModel->dragMoveAccept(dropPosition.destination, urls)) {
        m_lastDragMoveAccepted = true;
        setDropPosition(dropPosition);
        pEvent->acceptProposedAction();
    } else {
        m_lastDragMoveAccepted = false;
        // Remember the position, but don't show a line
        dropPosition.lineItem = QPersistentModelIndex();
        setDropPosition(dropPosition);
        pEvent->ignore();
    }
}

WLibrarySidebar::DropPosition WLibrarySidebar::dropPositionAt(const QPoint& pos) const {
    DropPosition result;
    const QModelIndex index = indexAt(pos);
    result.destination = index;
    const auto isMovable = [](const QModelIndex& idx) {
        return idx.isValid() && idx.flags().testFlag(Qt::ItemIsDragEnabled);
    };
    if (!isMovable(index)) {
        return result;
    }
    const QRect rect = visualRect(index);
    const int offset = pos.y() - rect.top();
    // Items can be dropped into folders, but only next to other items
    const bool isFolder = SidebarModel::isTrackSetFolder(index);
    const int edge = isFolder ? rect.height() / 4 : rect.height() / 2;
    if (offset < edge) {
        result.destination = index.parent();
        result.lineItem = index;
        result.levelItem = index;
    } else if (!isFolder || offset >= rect.height() - edge) {
        result.lineItem = index;
        result.lineBelow = true;
        if (isExpanded(index) && model()->hasChildren(index)) {
            // Between the folder and its first item
            result.levelItem = model()->index(0, 0, index);
            return result;
        }
        // Below the last item of a folder the horizontal position selects
        // the level, i.e. move left to drop next to the folder
        QModelIndex levelIndex = index;
        while (isMovable(levelIndex.parent()) &&
                levelIndex.row() == model()->rowCount(levelIndex.parent()) - 1 &&
                pos.x() < visualRect(levelIndex).left()) {
            levelIndex = levelIndex.parent();
        }
        result.levelItem = levelIndex;
        result.destination = levelIndex.parent();
    }
    return result;
}

void WLibrarySidebar::setDropPosition(const DropPosition& dropPosition) {
    if (m_dropPosition != dropPosition) {
        m_dropPosition = dropPosition;
        viewport()->update();
    }
}

void WLibrarySidebar::paintEvent(QPaintEvent* pEvent) {
    QTreeView::paintEvent(pEvent);
    if (!m_dropPosition.lineItem.isValid() || !m_dropPosition.levelItem.isValid()) {
        return;
    }
    const QRect rect = visualRect(m_dropPosition.lineItem);
    if (rect.isEmpty()) {
        return;
    }
    constexpr int kLineWidth = 2;
    const int left = visualRect(m_dropPosition.levelItem).left();
    const int top = m_dropPosition.lineBelow ? rect.bottom() + 1 : rect.top();
    QPainter painter(viewport());
    painter.fillRect(QRect(left,
                             qBound(0,
                                     top - kLineWidth / 2,
                                     viewport()->height() - kLineWidth),
                             viewport()->width() - left,
                             kLineWidth),
            palette().color(QPalette::Text));
}

void WLibrarySidebar::scrollContentsBy(int dx, int dy) {
    QTreeView::scrollContentsBy(dx, dy);
    if (m_dropPosition.lineItem.isValid()) {
        // Don't leave parts of the line behind
        viewport()->update();
    }
}

void WLibrarySidebar::timerEvent(QTimerEvent* pEvent) {
    if (pEvent->timerId() == m_expandTimer.timerId()) {
        QPoint pos = viewport()->mapFromGlobal(QCursor::pos());
        if (viewport()->rect().contains(pos)) {
            QModelIndex index = indexAt(pos);
            if (m_hoverIndex == index) {
                setExpanded(index, m_draggingSidebarItem || !isExpanded(index));
            }
        }
        m_expandTimer.stop();
        return;
    }
    QTreeView::timerEvent(pEvent);
}

// Drag-and-drop "drop" event. Occurs when something is dropped onto the track sources view
void WLibrarySidebar::dropEvent(QDropEvent* pEvent) {
    // qDebug() << "WLibrarySidebar::dropEvent";
    resetHoverIndexAndDragMoveResult();
    m_expandTimer.stop();
    toggleDragHoverPropertyAndUpdateStyle(false);

    if (!pEvent->mimeData()->hasUrls()) {
        pEvent->ignore();
        return;
    }
    // Drag-and-drop from an external application (eg. a file manager) or the
    // track table widget onto the sidebar.
    // Reset the selected items (if you had anything highlighted, it clears it)
    // this->selectionModel()->clear();
    SidebarModel* pSidebarModel = qobject_cast<SidebarModel*>(model());
    VERIFY_OR_DEBUG_ASSERT(pSidebarModel) {
        pEvent->ignore();
        return;
    }
    const QPoint pos = pEvent->position().toPoint();
    const QModelIndex destIndex = SidebarModel::containsMovableUrls(pEvent->mimeData())
            ? QModelIndex(dropPositionAt(pos).destination)
            : indexAt(pos);
    // pEvent->source() will return NULL if something is dropped from
    // a different application
    const QList<QUrl> urls = pEvent->mimeData()->urls();
    if (pSidebarModel->dropAccept(destIndex, urls, pEvent->source())) {
        pEvent->acceptProposedAction();
    } else {
        pEvent->ignore();
    }
}

void WLibrarySidebar::toggleDragHoverPropertyAndUpdateStyle(bool enabled) {
    // Set a custom QWidget property that allows to style drag-hovered items.
    // WLibrarySidebar[dragHover="true"]::item:hover {
    //   border: 1px solid white;
    // }
    // Then force-refresh the style.
    setProperty("dragHover", enabled);
    style()->unpolish(this);
    style()->polish(this);
    update();
}

void WLibrarySidebar::resetHoverIndexAndDragMoveResult() {
    m_hoverIndex = QModelIndex();
    m_lastDragMoveAccepted = false;
    setDropPosition(DropPosition());
}

void WLibrarySidebar::renameSelectedItem() {
    // Rename crate or playlist (internal, external, history)
    QModelIndex selIndex = selectedIndex();
    if (!selIndex.isValid() || hasMultiSelection()) {
        return;
    }
    emit renameItem(selIndex);
    return;
}

void WLibrarySidebar::toggleSelectedItem() {
    QModelIndex index = selectedIndex();
    if (index.isValid()) {
        // Activate the item so its content shows in the main library.
        emit clicked(index);
        // Expand or collapse the item as necessary.
        setExpanded(index, !isExpanded(index));
    }
}

bool WLibrarySidebar::isLeafNodeSelected() {
    QModelIndex index = selectedIndex();
    if (index.isValid()) {
        if(!index.model()->hasChildren(index)) {
            return true;
        }
        const SidebarModel* pSidebarModel = qobject_cast<const SidebarModel*>(index.model());
        if (pSidebarModel) {
            return pSidebarModel->hasTrackTable(index);
        }
    }
    return false;
}

bool WLibrarySidebar::isChildIndexSelected(const QModelIndex& index) {
    // qDebug() << "WLibrarySidebar::isChildIndexSelected" << index;
    if (!selectedIndex().isValid()) {
        return false;
    }
    SidebarModel* pSidebarModel = qobject_cast<SidebarModel*>(model());
    VERIFY_OR_DEBUG_ASSERT(pSidebarModel) {
        // qDebug() << " >> model() is not SidebarModel";
        return false;
    }
    QModelIndex translated = pSidebarModel->translateChildIndex(index);
    if (!translated.isValid()) {
        // qDebug() << " >> index can't be translated";
        return false;
    }
    return selectionModel()->isSelected(translated);
}

void WLibrarySidebar::setChildIndexExpanded(const QModelIndex& index, bool expand) {
    SidebarModel* pSidebarModel = qobject_cast<SidebarModel*>(model());
    VERIFY_OR_DEBUG_ASSERT(pSidebarModel) {
        return;
    }
    const QModelIndex translated = pSidebarModel->translateChildIndex(index);
    if (translated.isValid()) {
        setExpanded(translated, expand);
    }
}

bool WLibrarySidebar::isChildIndexExpanded(const QModelIndex& index) {
    SidebarModel* pSidebarModel = qobject_cast<SidebarModel*>(model());
    VERIFY_OR_DEBUG_ASSERT(pSidebarModel) {
        return false;
    }
    const QModelIndex translated = pSidebarModel->translateChildIndex(index);
    return translated.isValid() && isExpanded(translated);
}

bool WLibrarySidebar::isFeatureRootIndexSelected(LibraryFeature* pFeature) {
    // qDebug() << "WLibrarySidebar::isFeatureRootIndexSelected";
    QModelIndex selIndex = selectedIndex();
    if (!selIndex.isValid()) {
        return false;
    }
    SidebarModel* pSidebarModel = qobject_cast<SidebarModel*>(model());
    VERIFY_OR_DEBUG_ASSERT(pSidebarModel) {
        return false;
    }
    const QModelIndex rootIndex = pSidebarModel->getFeatureRootIndex(pFeature);
    return rootIndex == selIndex;
}

/// Invoked by actual keypresses (requires widget focus) and emulated keypresses
/// sent by LibraryControl
void WLibrarySidebar::keyPressEvent(QKeyEvent* pEvent) {
    // TODO(XXX) Should first keyEvent ensure previous item has focus? I.e. if the selected
    // item is not focused, require second press to perform the desired action.

    SidebarModel* pSidebarModel = qobject_cast<SidebarModel*>(model());
    QModelIndex selIndex = selectedIndex();
    if (pSidebarModel && selIndex.isValid() && pEvent->matches(QKeySequence::Paste)) {
        pSidebarModel->paste(selIndex);
        return;
    }

    if (pEvent->matches(QKeySequence::SelectAll)) {
        return;
    }

    focusSelectedIndex();

    switch (pEvent->key()) {
    case Qt::Key_Return:
        toggleSelectedItem();
        return;
    case Qt::Key_Down:
    case Qt::Key_Up:
    case Qt::Key_PageDown:
    case Qt::Key_PageUp:
    case Qt::Key_End:
    case Qt::Key_Home: {
        // Let the tree view move up and down for us. Modifiers are removed,
        // because they would select a range or move without selecting.
        pEvent->setModifiers(Qt::NoModifier);
        QTreeView::keyPressEvent(pEvent);
        // After the selection changed force-activate (click) the newly selected
        // item to save us from having to push "Enter".
        QModelIndex selIndex = selectedIndex();
        if (!selIndex.isValid()) {
            return;
        }
        // Ensure the new selection is visible even if it was already selected/
        // focused, like when the topmost item was selected but out of sight and
        // we pressed Up, Home or PageUp.
        scrollTo(selIndex);
        emit pressed(selIndex);
        return;
    }
    case Qt::Key_Right: {
        if (pEvent->modifiers() & Qt::ControlModifier) {
            emit setLibraryFocus(FocusWidget::TracksTable);
        } else {
            QTreeView::keyPressEvent(pEvent);
        }
        return;
    }
    case Qt::Key_Left: {
        // If an expanded item is selected let QTreeView collapse it
        QModelIndex selIndex = selectedIndex();
        if (!selIndex.isValid()) {
            return;
        }
        // collapse knot
        if (isExpanded(selIndex)) {
            QTreeView::keyPressEvent(pEvent);
            return;
        }
        // Else jump to its parent and activate it
        QModelIndex parentIndex = selIndex.parent();
        if (parentIndex.isValid()) {
            selectIndex(parentIndex);
            emit pressed(parentIndex);
        }
        return;
    }
    case Qt::Key_Escape:
        // Focus tracks table
        emit setLibraryFocus(FocusWidget::TracksTable);
        return;
    case kRenameSidebarItemShortcutKey: { // F2
        renameSelectedItem();
        return;
    }
    case kHideRemoveShortcutKey: { // Del (macOS: Cmd+Backspace)
        // Delete crate or playlist (internal, external, history)
        if (pEvent->modifiers() != kHideRemoveShortcutModifier) {
            return;
        }
        QModelIndex selIndex = selectedIndex();
        if (!selIndex.isValid() || hasMultiSelection()) {
            return;
        }
        emit deleteItem(selIndex);
        return;
    }
    default:
        QTreeView::keyPressEvent(pEvent);
    }
}

void WLibrarySidebar::mousePressEvent(QMouseEvent* pEvent) {
    // handle right click only in contextMenuEvent() to not select the clicked index
    if (pEvent->buttons().testFlag(Qt::RightButton)) {
        return;
    }
    m_multiSelectionClick = handleMultiSelectionClick(pEvent);
    if (m_multiSelectionClick) {
        pEvent->accept();
        return;
    }
    pEvent->setModifiers(Qt::NoModifier);
    QTreeView::mousePressEvent(pEvent);
    const QModelIndex index = indexAt(pEvent->position().toPoint());
    if (index.isValid()) {
        m_selectionAnchor = index;
    }
}

void WLibrarySidebar::mouseMoveEvent(QMouseEvent* pEvent) {
    if (m_multiSelectionClick) {
        return;
    }
    pEvent->setModifiers(Qt::NoModifier);
    QTreeView::mouseMoveEvent(pEvent);
}

void WLibrarySidebar::mouseReleaseEvent(QMouseEvent* pEvent) {
    if (m_multiSelectionClick) {
        m_multiSelectionClick = false;
        return;
    }
    pEvent->setModifiers(Qt::NoModifier);
    QTreeView::mouseReleaseEvent(pEvent);
}

void WLibrarySidebar::mouseDoubleClickEvent(QMouseEvent* pEvent) {
    // The second click of two fast clicks
    m_multiSelectionClick = handleMultiSelectionClick(pEvent);
    if (m_multiSelectionClick) {
        pEvent->accept();
        return;
    }
    QTreeView::mouseDoubleClickEvent(pEvent);
}

bool WLibrarySidebar::handleMultiSelectionClick(QMouseEvent* pEvent) {
    const bool range = pEvent->modifiers().testFlag(Qt::ShiftModifier);
    const bool toggle = pEvent->modifiers().testFlag(Qt::ControlModifier);
    if (pEvent->button() != Qt::LeftButton || (!range && !toggle)) {
        return false;
    }
    const QModelIndex index = indexAt(pEvent->position().toPoint());
    // Only folders, playlists and crates can be dragged
    if (!index.isValid() || !index.flags().testFlag(Qt::ItemIsDragEnabled)) {
        return false;
    }
    const auto rootOf = [](QModelIndex idx) {
        while (idx.parent().isValid()) {
            idx = idx.parent();
        }
        return idx;
    };
    const auto canExtendFrom = [&](const QModelIndex& idx) {
        return idx.isValid() && idx.flags().testFlag(Qt::ItemIsDragEnabled) &&
                rootOf(idx) == rootOf(index);
    };
    const QModelIndex selIndex = selectedIndex();
    if (range) {
        if (!m_selectionAnchor.isValid() || !selectionModel()->isSelected(m_selectionAnchor)) {
            m_selectionAnchor = selIndex;
        }
        if (!canExtendFrom(m_selectionAnchor)) {
            m_selectionAnchor = index;
        }
        selectRange(m_selectionAnchor, index);
    } else {
        QItemSelectionModel::SelectionFlags command = QItemSelectionModel::Toggle;
        if (!canExtendFrom(selIndex)) {
            command = QItemSelectionModel::ClearAndSelect;
        } else if (selIndex == index && !hasMultiSelection()) {
            // Don't deselect the last item
            command = QItemSelectionModel::NoUpdate;
        }
        selectionModel()->select(index, command);
        m_selectionAnchor = index;
    }
    selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
    return true;
}

void WLibrarySidebar::selectRange(const QModelIndex& from, const QModelIndex& to) {
    // Try both directions
    for (const auto& [first, last] : {std::pair(from, to), std::pair(to, from)}) {
        QItemSelection selection;
        for (QModelIndex index = first; index.isValid(); index = indexBelow(index)) {
            selection.select(index, index);
            if (index == last) {
                selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect);
                return;
            }
        }
    }
    // The other item is inside of a collapsed folder
    selectionModel()->select(to, QItemSelectionModel::ClearAndSelect);
}

bool WLibrarySidebar::hasMultiSelection() const {
    return selectionModel() && selectionModel()->selectedRows().size() > 1;
}

bool WLibrarySidebar::isIndexInMultiSelection(const QModelIndex& index) {
    return hasMultiSelection() && selectionModel()->isSelected(index);
}

QList<QUrl> WLibrarySidebar::selectedUrls() const {
    const auto* pSidebarModel = qobject_cast<const SidebarModel*>(model());
    if (!pSidebarModel || !selectionModel()) {
        return {};
    }
    return pSidebarModel->movableUrls(selectionModel()->selectedRows());
}

int WLibrarySidebar::scrollPosition() const {
    return verticalScrollBar()->value();
}

void WLibrarySidebar::restoreScrollPosition(int position) {
    // Update the scroll range first
    executeDelayedItemsLayout();
    updateGeometries();
    verticalScrollBar()->setValue(position);
}

void WLibrarySidebar::focusInEvent(QFocusEvent* pEvent) {
    // Clear the current index, i.e. remove the focus indicator
    selectionModel()->clearCurrentIndex();
    QTreeView::focusInEvent(pEvent);
}

void WLibrarySidebar::selectIndex(const QModelIndex& index, bool scrollToIndex) {
    // qDebug() << "WLibrarySidebar::selectIndex" << index << scrollToIndex;
    if (!index.isValid()) {
        return;
    }
    auto* pModel = new QItemSelectionModel(model());
    pModel->select(index, QItemSelectionModel::Select);
    if (selectionModel()) {
        selectionModel()->deleteLater();
    }
    if (scrollToIndex) {
        for (QModelIndex parentIndex = index.parent();
                parentIndex.isValid();
                parentIndex = parentIndex.parent()) {
            expand(parentIndex);
        }
    }
    setSelectionModel(pModel);
    if (!scrollToIndex) {
        // With auto-scroll enabled, setCurrentIndex() would scroll there.
        // Disable (and re-enable if we don't want to scroll, e.g. when selecting
        // AutoDJ from the menubar or during startup
        setAutoScroll(false);
    }
    setCurrentIndex(index);
    if (scrollToIndex) {
        scrollTo(index);
    } else {
        setAutoScroll(true);
    }
}

/// Selects a child index from a feature and ensures visibility
void WLibrarySidebar::selectChildIndex(const QModelIndex& index, bool selectItem) {
    SidebarModel* pSidebarModel = qobject_cast<SidebarModel*>(model());
    VERIFY_OR_DEBUG_ASSERT(pSidebarModel) {
        qDebug() << "model() is not SidebarModel";
        return;
    }
    QModelIndex translated = pSidebarModel->translateChildIndex(index);
    if (!translated.isValid()) {
        return;
    }

    if (selectItem) {
        auto* pModel = new QItemSelectionModel(pSidebarModel);
        pModel->select(translated, QItemSelectionModel::Select);
        if (selectionModel()) {
            selectionModel()->deleteLater();
        }
        setSelectionModel(pModel);
        setCurrentIndex(translated);
    }

    QModelIndex parentIndex = translated.parent();
    while (parentIndex.isValid()) {
        expand(parentIndex);
        parentIndex = parentIndex.parent();
    }
    scrollTo(translated, EnsureVisible);
}

QModelIndex WLibrarySidebar::selectedIndex() {
    auto* pSelectionModel = selectionModel();
    VERIFY_OR_DEBUG_ASSERT(pSelectionModel) {
        return QModelIndex();
    }
    QModelIndexList selectedIndices = pSelectionModel->selectedRows();
    if (selectedIndices.isEmpty()) {
        return QModelIndex();
    }
    const QModelIndex currentIndex = pSelectionModel->currentIndex();
    QModelIndex selIndex = selectedIndices.contains(currentIndex)
            ? currentIndex
            : selectedIndices.first();
    DEBUG_ASSERT(selIndex.isValid());
    return selIndex;
}

/// Refocus the selected item after right-click
void WLibrarySidebar::focusSelectedIndex() {
    auto* pSelectionModel = selectionModel();
    VERIFY_OR_DEBUG_ASSERT(pSelectionModel) {
        return;
    }
    // After the context menu was activated (and closed, with or without clicking
    // an action), the currentIndex is the right-clicked item.
    // If if the currentIndex is not selected, make the selection the currentIndex
    QModelIndex selIndex = selectedIndex();
    // The selected item may have been moved into a collapsed folder. Continue
    // from there instead of from the top of the sidebar.
    for (QModelIndex parentIndex = selIndex.parent();
            parentIndex.isValid();
            parentIndex = parentIndex.parent()) {
        if (!isExpanded(parentIndex)) {
            selIndex = parentIndex;
        }
    }
    if (selIndex.isValid() && selIndex != pSelectionModel->currentIndex()) {
        setCurrentIndex(selIndex);
    }
}

bool WLibrarySidebar::event(QEvent* pEvent) {
    if (pEvent->type() == QEvent::ToolTip) {
        updateTooltip();
    } else if (pEvent->type() == QEvent::LayoutRequest ||
            pEvent->type() == QEvent::Resize) {
        // Force-resize the header to expand the item's clickable area.
        //
        // Reason:
        // Currently, the sidebar header expands to the width of the widest item.
        // If the sidebar is wider than that, there's some space right next to
        // items that does not respond to clicks. This is somewhat frustration as
        // it is perceived inconsistent with the state when e.g. Playlist are
        // expanded and the entire 'Tracks' row responds to clicks.
        //
        // Desired appearance & behavior:
        // * full-width items (for click success)
        // * full item text (no elide)
        // * show horizontal scrollbars as needed
        //
        // Unfortunately, there's no combination of
        //   header()->setStretchLastSection(bool);
        //   header()->setSectionResizeMode(QHeaderView::ResizeMode);
        // to achieve that.
        //
        // Though we can listen to LayoutRequest and adjust the headers minimum
        // section size to viewport width (-1 for section separator?).
        // This event occurs after Show, Resize or model data change.
        header()->setMinimumSectionSize(viewport()->width() - 1);
    }
    return QTreeView::event(pEvent);
}

void WLibrarySidebar::slotSetFont(const QFont& font) {
    setFont(font);
    // Resize the feature icons to be a bit taller than the label's capital
    int iconSize = static_cast<int>(QFontMetrics(font).height() * 0.8);
    setIconSize(QSize(iconSize, iconSize));
}

void WLibrarySidebar::slotSetExpandOnHoverDelay(int delay) {
    m_hoverExpandDelay = delay;
}
