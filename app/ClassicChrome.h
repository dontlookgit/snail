#pragma once

#include <QHeaderView>
#include <QMenuBar>
#include <QPushButton>

// Classic chrome widgets that need custom painting beyond QSS:
//   MetalButton       — brushed-metal raised buttons (transport, mode, EQ, window)
//   TexturedMenuBar   — charcoal gradient toolbar with horizontal machined texture
//   TexturedHeaderView— metallic table header with horizontal texture
// All geometry and colors come from DesignTokens.h.

class MetalButton : public QPushButton {
    Q_OBJECT
public:
    enum class Kind { Transport, Mode, Eq, Window };

    MetalButton(Kind kind, const QString &iconResource, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    Kind m_kind;
};

class TexturedMenuBar : public QMenuBar {
    Q_OBJECT
public:
    explicit TexturedMenuBar(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

class TexturedHeaderView : public QHeaderView {
    Q_OBJECT
public:
    explicit TexturedHeaderView(QWidget *parent = nullptr);

protected:
    void paintSection(QPainter *painter, const QRect &rect, int logicalIndex) const override;
};
