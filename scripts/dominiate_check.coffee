# Run Dominiate's original bots head to head, to check the C ports in env/dominion/bots.h.
#
# Setup (once, outside this repo):
#   git clone https://github.com/rspeer/dominiate /path/to/dominiate   # tested at edc75b4
#   cd /path/to/dominiate && nix shell nixpkgs#nodejs -c npm install coffee-script@1.6.3
# Run:
#   nix shell nixpkgs#nodejs -c /path/to/dominiate/node_modules/.bin/coffee \
#     scripts/dominiate_check.coffee /path/to/dominiate 20000 BigSmithy.coffee BigMoney.coffee
# Compare with: env/dominion/sim match 20000 dm_smithy dm_bm
#
# Kingdom: First Game, with Chancellor in place of Merchant (Dominiate predates 2nd edition;
# none of these bots buys either card).
path = require 'path'
[dir, games, fa, fb] = process.argv[2...]
games = parseInt(games)
{State} = require path.join(dir, 'gameState')
{loadStrategy} = require path.join(dir, 'play')
print = (s) -> process.stdout.write(s + "\n")
console.log = (->)  # loadStrategy prints each filename
ais = [loadStrategy(path.join(dir, 'strategies', fa)), loadStrategy(path.join(dir, 'strategies', fb))]
names = (a.toString() for a in ais)
wins = {}
wins[n] = 0 for n in names
ties = 0
firstWins = 0
turns = 0
for i in [0...games]
  st = new State().setUpWithOptions(ais, {
    colonies: false, randomizeOrder: true, log: (->),
    require: ['Cellar', 'Chancellor', 'Market', 'Militia', 'Mine', 'Moat', 'Remodel', 'Smithy', 'Village', 'Workshop']
  })
  first = st.players[0].ai.toString()
  st.doPlay() until st.gameIsOver()
  w = st.getWinners()
  turns += Math.max((p.turnsTaken for p in st.players)...)
  if w.length > 1
    ties++
  else
    wins[w[0]]++
    firstWins++ if w[0] == first
pct = (x) -> (100 * x / games).toFixed(1) + "%"
print "#{games} games  #{names[0]} #{pct wins[names[0]]}  #{names[1]} #{pct wins[names[1]]}  " +
      "ties #{pct ties}  first-player wins #{pct firstWins}  avg turns/player #{(turns / games).toFixed(1)}"
