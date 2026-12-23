#ifndef SL_DUEL_H
#define SL_DUEL_H
#include "Game/game_loop.h"
#include "Net/net_udp.h"
/* Private two-player practice. The host owns the clock, scores and both HP values.
   Flag 16 distinguishes duel packets. No armor in this mode, armor carries guest HP. */
void sl_duel_begin(strike_game_loop *game,bool host);
void sl_duel_step(strike_game_loop *game,bool host,const strike_net_state *peer,
                  const strike_net_event_list *events,float elapsed);
#endif
