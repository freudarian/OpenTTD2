// Riverfold: the windows for the own company, its books, and how it does beside the others. See Docs/windows.md.
#pragma once
#include "rvui/sheet.h"

namespace rvui {

Sheet MakeCompany(const rv::World &world, const Ask &ask);   ///< Ask::about: which company, 0 the own one. Ask::tab: CompanyTab.
Sheet MakeFaceMaker(const rv::World &world, const Ask &ask); ///< Ask::filter: the face that the player tries. Empty: the one of now.
Sheet MakeBooks(const rv::World &world, const Ask &ask);     ///< Money by year. Ask::about: which company. Ask::other: 0 all rows, or one more than a rv::Row: what it came from. Ask::filter 0: so many years back.
Sheet MakeSubsidies(const rv::World &world, const Ask &ask);
Sheet MakeGraphs(const rv::World &world, const Ask &ask);    ///< Ask::tab: GraphTab. Ask::about: the line to look at. Ask::picked: lines that are hidden. Ask::filter 0: how many years.
Sheet MakeLeague(const rv::World &world, const Ask &ask);
Sheet MakeFinal(const rv::World &world, const Ask &ask);     ///< After the last year (NewsKind::Final), or when the last company of a player is bankrupt (NewsKind::GameOver).

Sheet MakeHistory(const rv::World &world, const Ask &ask);   ///< The book that a company writes by itself. Also of a company that is gone.

enum class CompanyTab : int32_t { Overview, Rating, Colours, COUNT };
enum class GraphTab : int32_t { Income, Profit, Carried, Rating, Worth, Prices, COUNT }; ///< Prices: what cargo earns after a trip that takes longer and longer.

/** The faces of the models have so many choices for each part: art::FACE_CHOICES. A test compares them. */
constexpr std::array<uint8_t, rv::FACE_PARTS> FACE_CHOICES = {8, 6, 20, 10, 12, 6, 8, 8, 9, 32};
std::array<uint8_t, rv::FACE_PARTS> Settled(const std::array<uint8_t, rv::FACE_PARTS> &parts); ///< The same as art::Settled.

/** Best results of all games on this computer. The game keeps them in a file of its own, because they belong to no world. */
struct Best { std::string company, manager; int32_t rating = 0, year = 0; int64_t worth = 0; };
Best BestOf(const rv::World &world, uint8_t company);        ///< To add to that file when the final screen opens. Rating 0 and no name: this company does not exist.
Part BestList(std::vector<Best> all, const Best &now);       ///< The best ten, to put into Sheet::parts of the final screen.

const std::vector<Maker> &CompanyWindows();

} // namespace rvui
