#pragma once

#include <QQuickFramebufferObject>
#include <QtQml/qqmlregistration.h>

namespace jellyfinqt::backend::mpv {

class MpvBackend;

class MpvVideoItem : public QQuickFramebufferObject {
    Q_OBJECT
    QML_ELEMENT

public:
    explicit MpvVideoItem(QQuickItem *parent = nullptr);

    static void setBackend(MpvBackend *backend);
    static MpvBackend *backend();

    Renderer *createRenderer() const override;

public slots:
    void onMpvUpdate();

private:
    static MpvBackend *s_backend;
};

} // namespace jellyfinqt::backend::mpv
