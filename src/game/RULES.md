# Globe / Age of Sail

Reach **160 points** before the other five powers. Each year from 1500 through 1550 gives you two orders. End the year when you're ready. Each rival then takes up to two orders, everyone collects income, and the next year begins. Unused orders expire. Losing your last port ends the campaign. If nobody reaches 160 by the end of 1550, the highest score wins. Ties go to the first power in the faction list.

This is an alternate history. The 99 ports use familiar place names, including some modern ones. Connections represent shipping lanes and overland transfers, including the crossings at Panama and Egypt.

## First voyage from Gdansk

1. Settle Riga for 47 gold. Its timber adds a new good to your grain trade.
2. Build a market in Gdansk for 15. You have 38 gold left and now earn 13 per year.
3. End the year. With 51 gold, you can settle another Baltic port or sign a trade pact with a rival. Check Copenhagen if you want to head west.
4. Save for navigation when you reach the ocean. Select a destination to check its requirements.

## Earning points

| Holding | Points |
| --- | ---: |
| Port | 6 |
| Distinct good in your ports | 3 |
| Market level | 3 |
| Fort level or ship | 1 |
| Navigation level | 5 |
| Trade pact | 8 per partner |

These points reflect your current holdings. Losing your only timber port costs its buildings, six points for the port and three for the timber.

## Delivery contracts

A contract requests two goods. Secure them by the end of the indicated year through your own ports or trade pacts. Click either good to visit a supplier. Any port with the right cargo qualifies. The first Baltic contract needs grain and timber, so holding Gdansk and Riga is enough.

Every power that fulfills its own contract earns 20 gold after rivals move. Contracts change every four years, with the last one due in 1550. The expected income in the top bar excludes this bonus.

## Orders

- **Settle** a neutral port linked to one of yours. Spend 45 gold plus 2 per existing port and 10 per required navigation level. The cheapest eligible link applies.
- **Research navigation** for 60, 95 and 130 gold. Level 0 covers local routes. Higher levels open longer crossings. For example, Lisbon to Ponta Delgada requires level 1, onward to San Juan requires 2, and Manila to Acapulco requires 3.
- **Build markets** for 25, 40 and 55 gold. Each level adds 3 annual gold. Your treasury earns 5 per year plus 2 per port and 1 per full 3,000 inhabitants in each port. New settlements start at 2,000. Every third year each holding gains 1,000 people up to 12,000.
- **Sign a trade pact** by selecting any rival holding. Pay 35 gold once. Both powers gain 4 gold per year and cannot attack each other. Breaking the pact costs an order and leaves a truce until next year. Elimination ends all of a power's agreements.
- **Recruit** two ships for 30 gold at any owned port. Your fleet serves every port. If you have 14 ships, 15 gold buys the final ship.
- **Fortify** for 20, 35 and 50 gold. Defense equals half the owner's fleet strength rounded down, plus 2 per fort level and 1 per full 5,000 inhabitants.
- **Attack** a linked rival port with at least two ships and strictly more strength than its defense. Pay 45 gold plus 5 per defense point. Victory costs two ships and removes one fort level. Population and markets stay intact.

## Choose a power

| Power | Home | Advantage |
| --- | --- | --- |
| Baltic League | Gdansk | Save 10 gold per market level |
| Lusitania | Lisbon | Save 25 gold per navigation level |
| Crescent | Alexandria | Add 2 to fleet strength |
| Malabar | Kochi | Earn 5 gold per market level instead of 3 |
| Ming | Quanzhou | Add 2 to every port's defense |
| Andes | Callao | Save 10 gold per settlement |

## Campaign tests

From the box root, use a dedicated scratch directory for the executable and test save.

```sh
export TMPDIR="$PWD/work/20261228-1838-globe/sim"
mkdir -p "$TMPDIR"
g++ -std=c++23 -O2 -Wall -Wextra -Wpedantic Projekt/Globe-Game/src/game/{game,tests}.cpp -o "$TMPDIR/test"
"$TMPDIR/test" "$TMPDIR"
```
