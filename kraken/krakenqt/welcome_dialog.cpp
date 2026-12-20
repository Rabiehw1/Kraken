// Modified by Kraken contributors on 2026-12-20 to turn services off by default and for Kraken's name.
#include "welcome_dialog.h"
#include "ui_welcome_dialog.h"

#include "gui_settings.h"
#include "shortcut_utils.h"
#include "qt_utils.h"

#include "Utilities/File.h"

#include <QPushButton>
#include <QCheckBox>
#include <QSvgWidget>

welcome_dialog::welcome_dialog(std::shared_ptr<gui_settings> gui_settings, bool is_manual_show, QWidget* parent)
	: QDialog(parent)
	, ui(new Ui::welcome_dialog)
	, m_gui_settings(std::move(gui_settings))
	, m_initial_stylesheet(m_gui_settings->GetValue(gui::m_currentStylesheet).toString())
{
	ui->setupUi(this);

	setAttribute(Qt::WA_DeleteOnClose);
	setWindowFlag(Qt::WindowCloseButtonHint, false); // disable the close button shown on the dialog's top right corner
	setModal(true);

	layout()->setSizeConstraint(QLayout::SetFixedSize);

	ui->icon_label->load(QStringLiteral(":/kraken.svg"));

	ui->label_desc->setText(gui::utils::make_paragraph(tr(
		"Kraken is an open-source PlayStation 3 emulator for Arcadia.\n"
		"It is based on %0, the open-source PlayStation 3 emulator written by the RPCS3 team and funded with %1.\n"
		"Kraken ships no Sony firmware or keys.")
		.arg(gui::utils::make_link(tr("RPCS3"), "https://rpcs3.net"))
		.arg(gui::utils::make_link(tr("Patreon"), "https://rpcs3.net/patreon"))));

	ui->label_info->setText(gui::utils::make_paragraph(tr(
		"To get started, put your %0 file next to Kraken and install the %1 you downloaded from Sony.\n"
		"RPCS3's %2 guide and %3 explain how to dump your own games and install the firmware.\n"
		"Please report problems with Kraken on %4, not to the RPCS3 team.")
		.arg(gui::utils::make_bold(tr("keys.txt")))
		.arg(gui::utils::make_bold(tr("PlayStation 3 firmware")))
		.arg(gui::utils::make_link(tr("Quickstart"), "https://rpcs3.net/quickstart"))
		.arg(gui::utils::make_link(tr("FAQ"), "https://rpcs3.net/faq"))
		.arg(gui::utils::make_link(tr("Kraken's GitHub page"), "https://github.com/Rabiehw1/Kraken/issues"))));

#ifdef __APPLE__
	ui->create_applications_menu_shortcut->setText(tr("&Create Launchpad shortcut"));
	ui->use_dark_theme->setVisible(false);
	ui->use_dark_theme->setEnabled(false);
#else
#ifndef _WIN32
	ui->create_applications_menu_shortcut->setText(tr("&Create Application Menu shortcut"));
#endif

	ui->use_dark_theme->setVisible(!is_manual_show);
	ui->use_dark_theme->setEnabled(!is_manual_show);
#endif

	ui->accept->setEnabled(is_manual_show);
	ui->reject->setVisible(!is_manual_show);
	ui->i_have_read->setVisible(!is_manual_show);
	ui->i_have_read->setChecked(is_manual_show);
	ui->show_at_startup->setChecked(m_gui_settings->GetValue(gui::ib_show_welcome).toBool());

	if (!is_manual_show)
	{
		connect(ui->i_have_read, &QCheckBox::clicked, this, [this](bool checked)
		{
			ui->accept->setEnabled(checked);
			ui->reject->setEnabled(!checked);
		});
	}

	connect(ui->show_at_startup, &QCheckBox::clicked, this, [this](bool checked)
	{
		m_gui_settings->SetValue(gui::ib_show_welcome, QVariant(checked));
	});

	connect(ui->accept, &QPushButton::clicked, this, &QDialog::accept); // trigger "accept" signal (setting also dialog's result code to QDialog::Accepted)
	connect(ui->reject, &QPushButton::clicked, this, &QDialog::reject); // trigger "reject" signal (setting also dialog's result code to QDialog::Rejected)

	connect(this, &QDialog::accepted, this, [this]() // "accept" signal's event handler
	{
		if (ui->create_desktop_shortcut->isChecked())
		{
			gui::utils::create_shortcut("Kraken", "", "", "", "Kraken", ":/kraken.svg", fs::get_temp_dir(), "", gui::utils::shortcut_location::desktop);
		}

		if (ui->create_applications_menu_shortcut->isChecked())
		{
			gui::utils::create_shortcut("Kraken", "", "", "", "Kraken", ":/kraken.svg", fs::get_temp_dir(), "", gui::utils::shortcut_location::applications);
		}
	});

	connect(this, &QDialog::rejected, this, [this]() // "reject" signal's event handler
	{
		// if the agreement on Kraken's usage conditions was not accepted by the user, always display the initial welcome dialog at next startup
		m_gui_settings->SetValue(gui::ib_show_welcome, QVariant(true));

		// Reset stylesheet (no need to request a stylesheet change since this dialog can only be rejected in the boot process, which causes kraken to quit)
		m_gui_settings->SetValue(gui::m_currentStylesheet, m_initial_stylesheet);
	});
}

void welcome_dialog::init_stylesheet()
{
	if (ui->use_dark_theme->isEnabled())
	{
		connect(ui->use_dark_theme, &QCheckBox::checkStateChanged, this, [this](Qt::CheckState state)
		{
			// Update stylesheet
			m_gui_settings->SetValue(gui::m_currentStylesheet, state == Qt::CheckState::Checked ? gui::DarkStylesheet : gui::DefaultStylesheet);
			Q_EMIT request_stylesheet_change();
		});

		ui->use_dark_theme->setChecked(gui::utils::dark_mode_active() || m_initial_stylesheet == gui::DarkStylesheet);
	}
}

welcome_dialog::~welcome_dialog()
{
}
