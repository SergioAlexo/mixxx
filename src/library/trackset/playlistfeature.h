#pragma once

#include <QModelIndex>
#include <QObject>
#include <QUrl>
#include <QVariant>
#include <gsl/pointers>

#include "library/trackset/baseplaylistfeature.h"
#include "library/trackset/tracksetfolderhelper.h"
#include "preferences/usersettings.h"
#include "util/parented_ptr.h"

class TreeItem;
class QPoint;

class PlaylistFeature : public BasePlaylistFeature {
    Q_OBJECT

  public:
    PlaylistFeature(
            Library* pLibrary,
            UserSettingsPointer pConfig);
    ~PlaylistFeature() override = default;

    QVariant title() override;

    bool dropAccept(const QList<QUrl>& urls, QObject* pSource) override;
    bool dropAcceptChild(const QModelIndex& index,
            const QList<QUrl>& urls,
            QObject* pSource) override;
    bool dragMoveAccept(const QList<QUrl>& urls) override;
    bool dragMoveAcceptChild(const QModelIndex& index, const QList<QUrl>& urls) override;

    void bindSidebarWidget(WLibrarySidebar* pSidebarWidget) override;

  public slots:
    void activateChild(const QModelIndex& index) override;
    void renameItem(const QModelIndex& index) override;
    void deleteItem(const QModelIndex& index) override;
    void onRightClick(const QPoint& globalPos) override;
    void onRightClickChild(const QPoint& globalPos, const QModelIndex& index) override;

  private slots:
    void slotPlaylistTableChanged(int playlistId) override;
    void slotPlaylistContentOrLockChanged(const QSet<int>& playlistIds) override;
    void slotPlaylistTableRenamed(int playlistId, const QString& newName) override;
    void slotFoldersChanged(TrackSetType type);
    void slotShufflePlaylist();
    void slotOrderTracksByCurrentPosition();
    void slotUnlockAllPlaylists();
    void slotDeleteAllUnlockedPlaylists();

  protected:
    void decorateChild(gsl::strict_not_null<TreeItem*> pChild, int playlistId) override;
    QList<IdAndLabel> createPlaylistLabels();
    QModelIndex constructChildModel(int selectedId);
    TrackSetFolderId destinationFolderId() const override;
    void addToAutoDJ(PlaylistDAO::AutoDJSendLoc loc) override;

  private:
    QString getRootViewHtml() const override;
    void rebuildChildModel(int deletedPlaylistId, bool scrollToSelection = true);
    QList<TrackId> trackIdsInFolder(const QModelIndex& index) const;

    TrackSetFolderHelper m_folderHelper;

    parented_ptr<QAction> m_pShufflePlaylistAction;
    parented_ptr<QAction> m_pOrderByCurrentPosAction;
    parented_ptr<QAction> m_pCreateFolderAction;
    parented_ptr<QAction> m_pRenameFolderAction;
    parented_ptr<QAction> m_pDeleteFolderAction;
    parented_ptr<QAction> m_pAnalyzeFolderAction;
    parented_ptr<QAction> m_pUnlockPlaylistsAction;
    parented_ptr<QAction> m_pDeleteAllUnlockedPlaylistsAction;
};
