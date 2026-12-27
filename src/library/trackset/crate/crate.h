#pragma once

#include "library/trackset/crate/crateid.h"
#include "library/trackset/tracksetfolder.h"
#include "util/db/dbnamedentity.h"

class Crate : public DbNamedEntity<CrateId> {
  public:
    explicit Crate(CrateId id = CrateId())
            : DbNamedEntity(id),
              m_locked(false),
              m_autoDjSource(false) {
    }
    ~Crate() override = default;

    TrackSetFolderId getFolderId() const {
        return m_folderId;
    }
    void setFolderId(TrackSetFolderId folderId) {
        m_folderId = folderId;
    }

    bool isLocked() const {
        return m_locked;
    }
    void setLocked(bool locked = true) {
        m_locked = locked;
    }

    bool isAutoDjSource() const {
        return m_autoDjSource;
    }
    void setAutoDjSource(bool autoDjSource = true) {
        m_autoDjSource = autoDjSource;
    }

  private:
    TrackSetFolderId m_folderId;
    bool m_locked;
    bool m_autoDjSource;
};
