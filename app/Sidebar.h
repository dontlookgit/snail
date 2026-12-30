#pragma once

#include <QHash>
#include <QString>
#include <QVector>
#include <QWidget>

#include <vector>

class SidebarRow;
class QVBoxLayout;

// Collapsible Deezer / Explore tree. The Deezer section is populated at runtime
// from the signed-in account's playlists (plus a special Liked Songs entry).
class Sidebar : public QWidget {
    Q_OBJECT
public:
    struct Entry {
        QString key;
        QString text;
        QString icon;
    };

    explicit Sidebar(QWidget *parent = nullptr);

    void setDeezerEntries(const QVector<Entry> &entries);
    void selectKey(const QString &key);
    QString selectedKey() const { return m_selectedKey; }

signals:
    void itemActivated(const QString &key);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Section {
        QString key;
        SidebarRow *header = nullptr;
        QWidget *children = nullptr;
        QVBoxLayout *childrenLayout = nullptr;
        bool expanded = true;
    };

    SidebarRow *makeRow(const QString &key, const QString &icon, const QString &text, bool group);
    void toggleSection(const QString &key);
    void activateChild(const QString &key);

    QVBoxLayout *m_layout = nullptr;
    std::vector<Section> m_sections;
    QHash<QString, SidebarRow *> m_children;
    QHash<QString, Section *> m_sectionByKey;
    Section *m_deezerSection = nullptr;
    QVector<QString> m_deezerKeys;
    QString m_selectedKey;
};
