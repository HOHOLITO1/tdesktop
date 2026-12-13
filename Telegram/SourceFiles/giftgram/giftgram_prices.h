/*
GiftGram: marketplace prices for unique gifts.
This file is part of a fork of Telegram Desktop, licensed under GPLv3.
*/
#pragma once

namespace Data {
struct UniqueGift;
} // namespace Data

namespace Main {
class Session;
} // namespace Main

namespace Ui {
class TableLayout;
} // namespace Ui

namespace GiftGram {

// Adds price rows to a unique gift box:
// - "Telegram": cheapest Telegram resale listing (in Stars) for this
//   model and for the whole collection, straight from Telegram;
// - "Markets": floor prices from MRKT / Portals via the GiftGram price
//   server (only when a server address is configured); each market name
//   opens that market (the server provides the link).
void AddMarketPricesRow(
	not_null<Ui::TableLayout*> table,
	not_null<Main::Session*> session,
	const Data::UniqueGift &unique);

} // namespace GiftGram
