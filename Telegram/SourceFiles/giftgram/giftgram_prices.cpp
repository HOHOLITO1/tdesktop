/*
GiftGram: marketplace prices for unique gifts.
This file is part of a fork of Telegram Desktop, licensed under GPLv3.
*/
#include "giftgram/giftgram_prices.h"

#include "data/data_star_gift.h"
#include "lang/lang_keys.h"
#include "ui/controls/table_rows.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/table_layout.h"
#include "ui/text/text_utilities.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QUrlQuery>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

namespace GiftGram {
namespace {

// Address of the GiftGram price server.
constexpr auto kPricesServer = "https://prices.giftgram.example";
constexpr auto kCacheTimeout = 5 * 60 * crl::time(1000);
constexpr auto kRequestTimeoutMs = 10000;

struct MarketPrice {
	QString name;
	QString url;
	double floor = 0.; // TON, model floor if known, else collection floor.
};

struct CacheEntry {
	std::vector<MarketPrice> prices;
	crl::time received = 0;
};

[[nodiscard]] QNetworkAccessManager &Manager() {
	static auto manager = new QNetworkAccessManager();
	return *manager;
}

[[nodiscard]] base::flat_map<QString, CacheEntry> &Cache() {
	static auto cache = base::flat_map<QString, CacheEntry>();
	return cache;
}

[[nodiscard]] QString FormatTon(double value) {
	const auto rounded = (value >= 100.)
		? QString::number(value, 'f', 0)
		: QString::number(value, 'f', (value >= 10.) ? 1 : 2);
	auto result = rounded;
	if (result.contains('.')) {
		while (result.endsWith('0')) {
			result.chop(1);
		}
		if (result.endsWith('.')) {
			result.chop(1);
		}
	}
	return result + u" TON"_q;
}

[[nodiscard]] std::vector<MarketPrice> ParsePrices(const QByteArray &data) {
	auto result = std::vector<MarketPrice>();
	const auto json = QJsonDocument::fromJson(data);
	if (!json.isObject()) {
		return result;
	}
	const auto markets = json.object().value(u"markets"_q).toArray();
	for (const auto &value : markets) {
		const auto market = value.toObject();
		auto price = MarketPrice{
			.name = market.value(u"name"_q).toString(),
			.url = market.value(u"url"_q).toString(),
		};
		const auto modelFloor = market.value(u"modelFloor"_q).toDouble();
		price.floor = (modelFloor > 0.)
			? modelFloor
			: market.value(u"floor"_q).toDouble();
		if (!price.name.isEmpty() && price.floor > 0.) {
			result.push_back(std::move(price));
		}
	}
	return result;
}

[[nodiscard]] TextWithEntities ComposeText(
		const std::vector<MarketPrice> &prices) {
	if (prices.empty()) {
		// "no data"
		return tr::marked(u"\u043D\u0435\u0442 \u0434\u0430\u043D\u043D\u044B\u0445"_q);
	}
	auto result = TextWithEntities();
	for (const auto &price : prices) {
		if (!result.empty()) {
			result.append(u" \u00B7 "_q);
		}
		const auto label = price.name + ' ' + FormatTon(price.floor);
		// Only open http(s) links that the server sent.
		const auto url = price.url.startsWith(u"https://"_q)
			? price.url
			: QString();
		result.append(url.isEmpty()
			? tr::marked(label)
			: tr::link(label, url));
	}
	return result;
}

void RequestPrices(
		const QString &collection,
		const QString &model,
		Fn<void(std::vector<MarketPrice>)> done) {
	const auto key = collection + '\n' + model;
	auto &cache = Cache();
	const auto i = cache.find(key);
	if (i != cache.end()
		&& i->second.received + kCacheTimeout > crl::now()) {
		done(i->second.prices);
		return;
	}
	auto url = QUrl(QString::fromLatin1(kPricesServer) + u"/v1/price"_q);
	auto query = QUrlQuery();
	query.addQueryItem(u"collection"_q, collection);
	query.addQueryItem(u"model"_q, model);
	url.setQuery(query);

	auto request = QNetworkRequest(url);
	request.setTransferTimeout(kRequestTimeoutMs);
	const auto reply = Manager().get(request);
	QObject::connect(reply, &QNetworkReply::finished, [=] {
		reply->deleteLater();
		auto prices = (reply->error() == QNetworkReply::NoError)
			? ParsePrices(reply->readAll())
			: std::vector<MarketPrice>();
		if (!prices.empty()) {
			Cache()[key] = CacheEntry{ prices, crl::now() };
		}
		done(std::move(prices));
	});
}

} // namespace

void AddMarketPricesRow(
		not_null<Ui::TableLayout*> table,
		const Data::UniqueGift &unique) {
	if (unique.title.isEmpty()) {
		return;
	}
	const auto label = Ui::AddTableRow(
		table,
		// "Markets" / "loading..."
		rpl::single(u"\u041C\u0430\u0440\u043A\u0435\u0442\u044B"_q),
		rpl::single(tr::marked(u"\u0437\u0430\u0433\u0440\u0443\u0437\u043A\u0430\u2026"_q)));
	const auto weak = QPointer<Ui::FlatLabel>(label.get());
	RequestPrices(unique.title, unique.model.name, [=](
			std::vector<MarketPrice> prices) {
		if (const auto strong = weak.data()) {
			strong->setMarkedText(ComposeText(prices));
		}
	});
}

} // namespace GiftGram
