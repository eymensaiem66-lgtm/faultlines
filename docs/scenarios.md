# Making your own war

Every `.txt` file in `assets/scenarios` shows up in the Scenarios tab. Copy one that is close to what you want, change it and restart the game. `.inc` files are shared pieces, and `today.inc` holds the armed groups on the modern map.

Countries are three-letter codes such as `DEU` or `USA`. Places are longitude then latitude. Put names with spaces in quotes. Lines starting with `#` are ignored.

## The start

| Line | Does |
| --- | --- |
| `title "Korean War"` | Name in the menu |
| `date 1950-06-25` | First day, which also decides the weapons that exist |
| `about "..."` | Text in the menu |
| `play KOR PRK USA` | Sides listed first |
| `view 127.5 37 20` | Where the camera opens, and the zoom |
| `include coldwar.inc` | Pull in a shared file |
| `scale gdp=8 total=3 otherarmy=.5` | Overall economy, army size, and army size of countries you don't list |

## Countries and borders

| Line | Does |
| --- | --- |
| `nation DEU "Germany" army=116 air=52 navy=11 q=1.4 gdp=430 people=86 gov=nationalist color=5a5f63` | Sets up a country. `-` keeps its usual name. `q` is troop quality, 1 is average |
| `own DEU DEU AUT CZE` | First code gets the land of the others |
| `poly DEU POL 13.9 54.4 17.9 55 ...` | First code gets the part of the second inside this outline |
| `town Lviv "Lwów"` | Renames a town |
| `capital YEM Aden` | Moves a capital |
| `mass DEU 17.8 51 2 36` | 36% of the army starts within 2 degrees of that point |

## Relations and wars

| Line | Does |
| --- | --- |
| `war "Name" DEU SVK / POL` | A war from day one |
| `bloc "Axis" DEU ITA` | An alliance |
| `lord GBR IND CAN` | First code controls the others |
| `pact DEU RUS 660` | No war between them for that many days |
| `hate DEU FRA -60` | Starting opinion |
| `sit 1940-05-10 FRA GBR` | They don't attack before then, and the computer leaves them alone too |

## Things that happen later

| Line | Does |
| --- | --- |
| `on 1939-09-17 war RUS POL` | Declares war |
| `on 1939-09-03 join GBR with POL against DEU` | Joins a war |
| `on 1944-06-06 land USA 18 -0.6 49.2` | New brigades arrive |
| `on 1967-06-10 truce ISR EGY` | Ends the war where the lines are |

The existing files show the rest, including `rebels`, `hold` and `occupy`, which set up armed groups.

`rackets CODE cocaine=2 protection=1` sets what a group lives off, each from 0 to 6. The trades are cocaine, heroin, synth, cannabis, guns, fuel, gold, goods and protection. Add `hide` to the end of a `rebels` line for a group that starts in hiding and holds no land.
