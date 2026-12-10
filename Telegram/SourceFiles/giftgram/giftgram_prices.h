/*
GiftGram: marketplace prices for unique gifts.
This file is part of a fork of Telegram Desktop, licensed under GPLv3.
*/
#pragma once

namespace Data {
struct UniqueGift;
} // namespace Data

namespace Ui {
class TableLayout;
} // namespace Ui

namespace GiftGram {

// Adds a "Markets" row with floor prices from MRKT / Portals.
// Prices come from the GiftGram price server; each market name
// opens that market (the server provides the link).
void AddMarketPricesRow(
	not_null<Ui::TableLayout*> table,
	const Data::UniqueGift &unique);

} // namespace GiftGram
