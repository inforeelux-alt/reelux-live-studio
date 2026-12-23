#include "OBSAbout.hpp"

#include <widgets/OBSBasic.hpp>
#include <utility/RemoteTextThread.hpp>

#include <qt-wrappers.hpp>

#include <json11.hpp>

#include "moc_OBSAbout.cpp"

using namespace json11;

extern bool steam;

OBSAbout::OBSAbout(QWidget *parent) : QDialog(parent), ui(new Ui::OBSAbout)
{
	setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

	ui->setupUi(this);

	QString bitness;

	if (sizeof(void *) == 4) {
		bitness = " (32 bit)";
	} else if (sizeof(void *) == 8) {
		bitness = " (64 bit)";
	}

	QString ver = obs_get_version_string();

	ui->version->setText(ver + bitness);

	ui->contribute->setText(QTStr("About.Contribute"));

	if (steam) {
		delete ui->donate;
	} else {
		ui->donate->setText("&nbsp;&nbsp;<a href='https://reelux-gallery.vercel.app'>" + QStringLiteral("REELUX Gallery") +
				    "</a>");
		ui->donate->setTextInteractionFlags(Qt::TextBrowserInteraction);
		ui->donate->setOpenExternalLinks(true);
	}

	ui->getInvolved->setText("&nbsp;&nbsp;<a href='https://reelux-gallery.vercel.app/send'>" +
				 QStringLiteral("Direct Laptop Send") + "</a>");
	ui->getInvolved->setTextInteractionFlags(Qt::TextBrowserInteraction);
	ui->getInvolved->setOpenExternalLinks(true);

	ui->about->setText("<a href='#'>" + QTStr("About") + "</a>");
	ui->authors->setText("<a href='#'>" + QTStr("About.Authors") + "</a>");
	ui->license->setText("<a href='#'>" + QTStr("About.License") + "</a>");

	ui->name->setProperty("class", "text-heading");
	ui->version->setProperty("class", "text-large");
	ui->about->setProperty("class", "bg-base");
	ui->authors->setProperty("class", "bg-base");
	ui->license->setProperty("class", "bg-base");
	ui->info->setProperty("class", "");

	connect(ui->about, &ClickableLabel::clicked, this, &OBSAbout::ShowAbout);
	connect(ui->authors, &ClickableLabel::clicked, this, &OBSAbout::ShowAuthors);
	connect(ui->license, &ClickableLabel::clicked, this, &OBSAbout::ShowLicense);

	ShowAbout();
}

void OBSAbout::ShowAbout()
{
	QString text;
	text += "<h1>Reelux.stream</h1>";
	text += "<p>Live streaming and recording studio designed for creators, styled after REELUX Gallery.</p>";
	text += "<p>Supports native studio plugins, hardware encoding, multi-track audio, and custom scenes.</p>";
	text += "<p><a href=\"https://reelux-gallery.vercel.app\">reelux-gallery.vercel.app</a></p>";
	ui->textBrowser->setHtml(text);
	ui->about->setProperty("class", "bg-base");
	ui->authors->setProperty("class", "");
	ui->license->setProperty("class", "");
	ui->about->setStyleSheet("font-weight: bold;");
	ui->authors->setStyleSheet("");
	ui->license->setStyleSheet("");
}

void OBSAbout::ShowAuthors()
{
	std::string path;
	QString fallback = QStringLiteral("Reelux.stream\n\nDeveloped & Maintained by REELUX Studio Team & REELUX Engineering Staff.\nhttps://reelux-gallery.vercel.app");

#ifdef __APPLE__
	if (!GetDataFilePath("AUTHORS", path)) {
#else
	if (!GetDataFilePath("authors/AUTHORS", path)) {
#endif
		ui->textBrowser->setPlainText(fallback);
		return;
	}

	BPtr<char> text = os_quick_read_utf8_file(path.c_str());

	if (!text || !*text) {
		ui->textBrowser->setPlainText(fallback);
		return;
	}

	ui->textBrowser->setPlainText(QT_UTF8(text));
}

void OBSAbout::ShowLicense()
{
	std::string path;
	QString header = QStringLiteral(
		"Reelux.stream — REELUX Studio End-User & Broadcast License Notice\n"
		"Copyright (c) 2026 REELUX Studio. All Reelux.stream branding, UI themes, and studio modules are maintained by REELUX Team & REELUX Staff.\n"
		"https://reelux-gallery.vercel.app\n\n");

	if (!GetDataFilePath("license/gplv2.txt", path)) {
		ui->textBrowser->setPlainText(header);
		return;
	}

	BPtr<char> text = os_quick_read_utf8_file(path.c_str());

	if (!text || !*text) {
		ui->textBrowser->setPlainText(header);
		return;
	}

	ui->textBrowser->setPlainText(header + QT_UTF8(text));
}
