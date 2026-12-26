// The film maker's hooks as they are without any of one's own (film_cards.h).
#include "film_cards.h"

namespace LandFilm
{
	void Cards(const Moment&, std::vector<Card>&) {}
	double Haze(const Moment&) { return 1.0; }
}
