// SPDX-License-Identifier: GPL-2.0-or-later

#include "contrastcursorconfig.h"

#include <KCModule>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QCheckBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QLabel>
#include <QVBoxLayout>

namespace KWin
{

class ContrastCursorKcm : public KCModule
{
    Q_OBJECT

public:
    ContrastCursorKcm(QObject *parent, const KPluginMetaData &metadata)
        : KCModule(parent, metadata)
        , m_config(KSharedConfig::openConfig(QStringLiteral("kwinrc")))
    {
        auto *layout = new QVBoxLayout(widget());
        auto *alwaysInvert = new QCheckBox(metadata.name(), widget());
        alwaysInvert->setObjectName(QStringLiteral("kcfg_AlwaysInvert"));
        alwaysInvert->setAccessibleDescription(metadata.description());
        layout->addWidget(alwaysInvert);

        auto *description = new QLabel(metadata.description(), widget());
        description->setWordWrap(true);
        layout->addWidget(description);
        layout->addStretch();
        addConfig(&m_config, widget());
    }

    void save() override
    {
        KCModule::save();
        auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
                                                      QStringLiteral("/Effects"),
                                                      QStringLiteral("org.kde.kwin.Effects"),
                                                      QStringLiteral("reconfigureEffect"));
        message << QStringLiteral("contrastcursor");
        QDBusConnection::sessionBus().send(message);
    }

private:
    ContrastCursorConfig m_config;
};

}

K_PLUGIN_FACTORY_WITH_JSON(ContrastCursorKcmFactory, "contrastcursor_kcm.json",
                           registerPlugin<KWin::ContrastCursorKcm>();)

#include "contrastcursor_kcm.moc"
