/******************************************************************************
    Copyright (C) 2023 by Lain Bailey <lain@obsproject.com>
                          Zachary Lund <admin@computerquip.com>
                          Philippe Groarke <philippe.groarke@gmail.com>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
******************************************************************************/

#include "OBSBasic.hpp"

#include <dialogs/OBSWhatsNew.hpp>

#ifdef _WIN32
#include <utility/AutoUpdateThread.hpp>
#endif
#ifdef ENABLE_SPARKLE_UPDATER
#include <utility/MacUpdateThread.hpp>
#include <utility/OBSSparkle.hpp>
#endif
#if defined(_WIN32) || defined(WHATSNEW_ENABLED)
#include <utility/WhatsNewBrowserInitThread.hpp>
#include <utility/models/whatsnew.hpp>
#endif

#ifdef BROWSER_AVAILABLE
#include <browser-panel.hpp>
#endif
#include <qt-wrappers.hpp>

#include <utility/RemoteTextThread.hpp>
#include <QDesktopServices>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#define UPDATE_CHECK_INTERVAL (60 * 60 * 24 * 60) /* 60 days (once every 2 months) */
#define REELUX_RELEASES_API "https://api.github.com/repos/inforeelux-alt/reelux-live-studio/releases/latest"
#define REELUX_RELEASES_PAGE "https://github.com/inforeelux-alt/reelux-live-studio/releases/tag/latest"

struct QCef;
struct QCefCookieManager;

extern QCef *cef;
extern QCefCookieManager *panel_cookies;

using namespace std;

namespace {

QPointer<OBSWhatsNew> obsWhatsNew;

template<typename OBSRef> struct SignalContainer {
	OBSRef ref;
	vector<shared_ptr<OBSSignal>> handlers;
};
} // namespace

void OBSBasic::ReceivedIntroJson(const std::string &text)
{
#ifdef WHATSNEW_ENABLED
	if (isClosing()) {
		return;
	}

	WhatsNewList items;
	try {
		nlohmann::json json = nlohmann::json::parse(text);
		items = json.get<WhatsNewList>();
	} catch (nlohmann::json::exception &e) {
		blog(LOG_WARNING, "Parsing whatsnew data failed: %s", e.what());
		return;
	}

	std::string info_url;
	int info_increment = -1;

	/* check to see if there's an info page for this version */
	for (const WhatsNewItem &item : items) {
		if (item.os) {
			WhatsNewPlatforms platforms = *item.os;
#ifdef _WIN32
			if (!platforms.windows) {
				continue;
			}
#elif defined(__APPLE__)
			if (!platforms.macos) {
				continue;
			}
#else
			if (!platforms.linux) {
				continue;
			}
#endif
		}

		int major = 0;
		int minor = 0;

		sscanf(item.version.c_str(), "%d.%d", &major, &minor);
		if (major == LIBOBS_API_MAJOR_VER && minor == LIBOBS_API_MINOR_VER &&
		    item.RC == OBS_RELEASE_CANDIDATE && item.Beta == OBS_BETA) {
			info_url = item.url;
			info_increment = item.increment;
		}
	}

	/* this version was not found, or no info for this version */
	if (info_increment == -1) {
		return;
	}

#if OBS_RELEASE_CANDIDATE > 0
	constexpr const char *lastInfoVersion = "InfoLastRCVersion";
#elif OBS_BETA > 0
	constexpr const char *lastInfoVersion = "InfoLastBetaVersion";
#else
	constexpr const char *lastInfoVersion = "InfoLastVersion";
#endif
	constexpr uint64_t currentVersion = (uint64_t)LIBOBS_API_VER << 16ULL | OBS_RELEASE_CANDIDATE << 8ULL |
					    OBS_BETA;
	uint64_t lastVersion = config_get_uint(App()->GetAppConfig(), "General", lastInfoVersion);
	int current_version_increment = -1;

	if ((lastVersion & ~0xFFFF0000ULL) < (currentVersion & ~0xFFFF0000ULL)) {
		config_set_int(App()->GetAppConfig(), "General", "InfoIncrement", -1);
		config_set_uint(App()->GetAppConfig(), "General", lastInfoVersion, currentVersion);
	} else {
		current_version_increment = config_get_int(App()->GetAppConfig(), "General", "InfoIncrement");
	}

	if (info_increment <= current_version_increment) {
		return;
	}

	config_set_int(App()->GetAppConfig(), "General", "InfoIncrement", info_increment);
	config_save_safe(App()->GetAppConfig(), "tmp", nullptr);

	cef->init_browser();

	WhatsNewBrowserInitThread *wnbit = new WhatsNewBrowserInitThread(QT_UTF8(info_url.c_str()));

	connect(wnbit, &WhatsNewBrowserInitThread::Result, this, &OBSBasic::ShowWhatsNew, Qt::QueuedConnection);

	whatsNewInitThread.reset(wnbit);
	whatsNewInitThread->start();

#else
	UNUSED_PARAMETER(text);
#endif
}

void OBSBasic::ShowWhatsNew(const QString &url)
{
#ifdef BROWSER_AVAILABLE
	if (isClosing()) {
		return;
	}

	if (obsWhatsNew) {
		obsWhatsNew->close();
	}

	obsWhatsNew = new OBSWhatsNew(this, QT_TO_UTF8(url));
#else
	UNUSED_PARAMETER(url);
#endif
}

void OBSBasic::TimedCheckForUpdates()
{
	if (App()->IsUpdaterDisabled())
		return;
	// Silently check ONLY Reelux.stream's GitHub Releases (never upstream obsproject.com / OBS Studio)
	CheckForUpdates(false);
}

void OBSBasic::CheckForUpdates(bool manualUpdate)
{
	// Completely disable upstream obsproject.com / Sparkle OBS Studio popups on both macOS and Windows.
	// Check only Reelux.stream's official GitHub release.
	if (ui->actionCheckForUpdates)
		ui->actionCheckForUpdates->setEnabled(false);

	long long now = (long long)time(nullptr);
	config_set_int(App()->GetAppConfig(), "General", "LastReeluxUpdateCheck", now);

	std::string prevTag = config_get_string(App()->GetAppConfig(), "General", "LastReeluxReleaseStamp")
				      ? config_get_string(App()->GetAppConfig(), "General", "LastReeluxReleaseStamp")
				      : "";

	std::vector<std::string> headers = {"User-Agent: Reelux.stream"};
	RemoteTextThread *thread = new RemoteTextThread(REELUX_RELEASES_API, std::move(headers), "application/json", "", 8);
	connect(thread, &RemoteTextThread::Result, this, [this, manualUpdate, prevTag](const std::string &text, const std::string &error) {
		if (ui->actionCheckForUpdates)
			ui->actionCheckForUpdates->setEnabled(true);
		if (!error.empty() || text.empty())
			return; // Offline: fail silently

		QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromRawData(text.data(), static_cast<int>(text.size())));
		if (!doc.isObject())
			return;
		QJsonObject obj = doc.object();
		QJsonArray assets = obj.value("assets").toArray();

		QString assetStamp;
		QString downloadUrl;
#ifdef _WIN32
		const QString targetName = QStringLiteral("Reelux.stream-Windows-x64-Setup.exe");
#else
		const QString targetName = QStringLiteral("Reelux.stream-macOS-arm64.dmg");
#endif
		for (const auto &v : assets) {
			QJsonObject a = v.toObject();
			if (a.value("name").toString() == targetName) {
				assetStamp = a.value("updated_at").toString();
				downloadUrl = a.value("browser_download_url").toString();
				break;
			}
		}
		if (assetStamp.isEmpty() || downloadUrl.isEmpty())
			return;

		// On first run, record current release timestamp without nagging immediately
		if (prevTag.empty() && !manualUpdate) {
			config_set_string(App()->GetAppConfig(), "General", "LastReeluxReleaseStamp", QT_TO_UTF8(assetStamp));
			return;
		}
		if (!manualUpdate && assetStamp == QString::fromUtf8(prevTag.c_str()))
			return;

		// Show branded in-app Reelux.stream update prompt (never OBS Studio!)
		QMessageBox::StandardButton choice = QMessageBox::question(
			this,
			QStringLiteral("Reelux.stream Update Available"),
			QStringLiteral("A new update for Reelux.stream is available.\n\nYour custom scenes, settings, and branding will be preserved.\n\nUpdate Reelux.stream now?"),
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::Yes);
		config_set_string(App()->GetAppConfig(), "General", "LastReeluxReleaseStamp", QT_TO_UTF8(assetStamp));
		if (choice != QMessageBox::Yes)
			return;

		ShowStatusBarMessage(QStringLiteral("Your Reelux.stream is being updated..."));

#ifdef _WIN32
		// Download and install the latest Reelux.stream Windows EXE + bundled plugins (/S)
		QString tempExe = QStandardPaths::writableLocation(QStandardPaths::TempLocation) +
				  QStringLiteral("/Reelux.stream-Windows-x64-Setup.exe");
		QString psCmd = QStringLiteral(
			"try { Invoke-WebRequest -Uri '%1' -OutFile '%2' -UseBasicParsing; Start-Process -FilePath '%2' -ArgumentList '/S' -Wait } catch {}")
					.arg(downloadUrl, tempExe);
		QProcess::startDetached(QStringLiteral("powershell.exe"),
					{QStringLiteral("-NoProfile"), QStringLiteral("-NonInteractive"),
					 QStringLiteral("-WindowStyle"), QStringLiteral("Hidden"),
					 QStringLiteral("-Command"), psCmd});
#else
		QDesktopServices::openUrl(QUrl(downloadUrl));
#endif
	});
	updateCheckThread.reset(thread);
	thread->start();
}

void OBSBasic::MacBranchesFetched(const QString &branch, bool manualUpdate)
{
#ifdef ENABLE_SPARKLE_UPDATER
	static OBSSparkle *updater;

	if (!updater) {
		updater = new OBSSparkle(QT_TO_UTF8(branch), ui->actionCheckForUpdates);
		return;
	}

	updater->setBranch(QT_TO_UTF8(branch));
	updater->checkForUpdates(manualUpdate);
#else
	UNUSED_PARAMETER(branch);
	UNUSED_PARAMETER(manualUpdate);
#endif
}
