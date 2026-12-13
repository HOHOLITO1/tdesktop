/*
GiftGram: marketplace prices for unique gifts.
This file is part of a fork of Telegram Desktop, licensed under GPLv3.
*/
#include "giftgram/giftgram_prices.h"

#include "data/data_star_gift.h"
#include "lang/lang_keys.h"
#include "lang/lang_tag.h"
#include "main/main_session.h"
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

// Address of the GiftGram price server. Empty: the "Markets" row is hidden.
constexpr auto kPricesServer = "";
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

struct TelegramFloors {
	std::optional<int64> model; // nullopt: still loading, 0: none listed.
	std::optional<int64> collection;
};

[[nodiscard]] int64 CheapestStars(const Data::ResaleGiftsDescriptor &info) {
	auto result = int64(0);
	for (const auto &gift : info.list) {
		const auto stars = gift.unique
			? int64(gift.unique->starsForResale)
			: int64(0);
		if (stars > 0 && (!result || stars < result)) {
			result = stars;
		}
	}
	return result;
}

[[nodiscard]] TextWithEntities ComposeTelegramText(
		const TelegramFloors &floors) {
	if (!floors.model && !floors.collection) {
		// "loading..."
		return tr::marked(u"\u0437\u0430\u0433\u0440\u0443\u0437\u043A\u0430\u2026"_q);
	}
	const auto part = [](std::optional<int64> value, const QString &what) {
		if (!value) {
			return QString();
		}
		return (*value > 0)
			// "from N <star> <what>"
			? (u"\u043E\u0442 "_q
				+ Lang::FormatCountDecimal(*value)
				+ u" \u2B50 "_q
				+ what)
			// "<what>: none on sale"
			: (what + u": \u043D\u0435\u0442 \u0432 \u043F\u0440\u043E\u0434\u0430\u0436\u0435"_q);
	};
	auto parts = QStringList();
	// "model"
	if (const auto text = part(floors.model, u"\u043C\u043E\u0434\u0435\u043B\u044C"_q); !text.isEmpty()) {
		parts.push_back(text);
	}
	// "collection"
	if (const auto text = part(floors.collection, u"\u043A\u043E\u043B\u043B\u0435\u043A\u0446\u0438\u044F"_q); !text.isEmpty()) {
		parts.push_back(text);
	}
	return tr::marked(parts.join(u" \u00B7 "_q));
}

void AddTelegramPriceRow(
		not_null<Ui::TableLayout*> table,
		not_null<Main::Session*> session,
		const Data::UniqueGift &unique) {
	if (!unique.initialGiftId) {
		return;
	}
	const auto label = Ui::AddTableRow(
		table,
		rpl::single(u"Telegram"_q),
		rpl::single(ComposeTelegramText({})));
	const auto state = label->lifetime().make_state<TelegramFloors>();
	const auto update = [=] {
		label->setMarkedText(ComposeTelegramText(*state));
	};

	auto modelFilter = Data::ResaleGiftsFilter{
		.sort = Data::ResaleGiftsSort::Price,
		.starsOnly = true,
	};
	modelFilter.attributes.emplace(Data::IdFor(unique.model));
	Data::ResaleGiftsSlice(
		session,
		unique.initialGiftId,
		modelFilter
	) | rpl::on_next([=](const Data::ResaleGiftsDescriptor &info) {
		state->model = CheapestStars(info);
		update();
	}, label->lifetime());

	Data::ResaleGiftsSlice(
		session,
		unique.initialGiftId,
		Data::ResaleGiftsFilter{
			.sort = Data::ResaleGiftsSort::Price,
			.starsOnly = true,
		}
	) | rpl::on_next([=](const Data::ResaleGiftsDescriptor &info) {
		state->collection = CheapestStars(info);
		update();
	}, label->lifetime());
}

} // namespace

void AddMarketPricesRow(
		not_null<Ui::TableLayout*> table,
		not_null<Main::Session*> session,
		const Data::UniqueGift &unique) {
	AddTelegramPriceRow(table, session, unique);
	if (unique.title.isEmpty() || !*kPricesServer) {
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
