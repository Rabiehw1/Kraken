// Modified by Kraken contributors on 2026-12-20 to turn services off by default and for Kraken's name.
#include "about_dialog.h"
#include "ui_about_dialog.h"

#include "kraken_version.h"
#include "qt_utils.h"

#include <QDesktopServices>
#include <QUrl>
#include <QSvgWidget>

about_dialog::about_dialog(QWidget* parent) : QDialog(parent), ui(new Ui::about_dialog)
{
	ui->setupUi(this);
	setAttribute(Qt::WA_DeleteOnClose);

	ui->close->setDefault(true);
	ui->icon->load(QStringLiteral(":/kraken.svg"));
	ui->version->setText(tr("Kraken Version: %1").arg(QString::fromStdString(kraken::get_verbose_version())));
	ui->description->setText(gui::utils::make_paragraph(tr(
		"Kraken is an open-source PlayStation 3 emulator for Arcadia.\n"
		"It is based on %0, the open-source PlayStation 3 emulator and debugger written by the RPCS3 team and funded with %1.\n"
		"The people below are RPCS3's developers, contributors and supporters: almost all of Kraken is their work.\n"
		"Please report problems with Kraken on Kraken's GitHub page, not to the RPCS3 team.")
		.arg(gui::utils::make_link(tr("RPCS3"), "https://rpcs3.net"))
		.arg(gui::utils::make_link(tr("Patreon"), "https://rpcs3.net/patreon"))));

	// Events
	// Kraken: RPCS3's forum and Discord are for RPCS3, so Kraken doesn't send its players there.
	ui->forum->setVisible(false);
	ui->discord->setVisible(false);
	ui->gitHub->setText(tr("Kraken on GitHub"));
	ui->website->setText(tr("RPCS3 website"));
	ui->wiki->setText(tr("RPCS3 wiki"));
	ui->patreon->setText(tr("Support RPCS3"));
	connect(ui->gitHub, &QPushButton::clicked, [] { QDesktopServices::openUrl(QUrl("https://github.com/Rabiehw1/Kraken")); });
	connect(ui->website, &QPushButton::clicked, [] { QDesktopServices::openUrl(QUrl("https://rpcs3.net")); });
	connect(ui->forum, &QPushButton::clicked, [] { QDesktopServices::openUrl(QUrl("https://forums.rpcs3.net")); });
	connect(ui->patreon, &QPushButton::clicked, [] { QDesktopServices::openUrl(QUrl("https://rpcs3.net/patreon")); });
	connect(ui->discord, &QPushButton::clicked, [] { QDesktopServices::openUrl(QUrl("https://discord.gg/rpcs3")); });
	connect(ui->wiki, &QPushButton::clicked, [] { QDesktopServices::openUrl(QUrl("https://wiki.rpcs3.net/index.php?title=Main_Page")); });
	connect(ui->close, &QPushButton::clicked, this, &QWidget::close);
}

about_dialog::~about_dialog()
{
}
