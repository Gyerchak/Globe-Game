# Hosted multiplayer

A private campaign supports **2–6 people**. The host can run the game or run a dedicated Linux process without a display, map files or GPU. Each room uses one TCP port. Android and iOS join the same rooms starting with v0.4. Allow local network access when prompted. Keep mobile clients in the foreground or rejoin with their original profile. Use the same game build for every participant.

## Host from the game

1. Run `./Globe --multiplayer` or press **M** at the title screen.
2. Select **Change address** until you see your LAN or private gaming network address. `127.0.0.1` is for testing on one computer.
3. Choose **Host new game**. Select **Copy invite** and share the whole invitation privately. Keep this instance running.
4. Friends choose **Multiplayer → Paste invite and join** or press **Ctrl+V** on the multiplayer screen.
5. Click an open power. Wait for the whole group to join before everyone clicks **Ready to play**. The campaign starts automatically when at least two people are present and all are ready. Each unclaimed power becomes an AI rival.

![Multiplayer lobby with the host and one guest](lobby.png)

In-game hosting listens on the selected interface at TCP 38765. Leaving via **Stop hosting**, the main menu or Quit stops the embedded server. **Resume hosting** restores the latest hosted room on this computer. After a network address changes, share the newly generated invite. Guests can use **Rejoin last server** while the old address remains reachable.

## Dedicated Linux server

For a separate Linux host, `make server-package` produces `build/globe-server-source.tar.gz` with the server sources, tests, documentation and license. Extract the archive and enter `globe-server/` on the host. The server package contains no credentials, player data, map files or compiled binaries.

From the extracted folder or the project directory, build just the server. It uses a C++23 compiler, GNU Make, pkg-config, ZeroMQ with CURVE support, libsodium and their development headers. On Arch the networking packages are `zeromq` and `libsodium`. There is no SDL, Vulkan or desktop dependency for this target.

```sh
make -j4 GlobeServer
./GlobeServer --bind 127.0.0.1 --port 38765 --room rooms/baltic
```

For a hosted Linux machine, replace the example hostname with its player-facing DNS name or IPv4 address. Run the server as an ordinary user. Binding all interfaces is an explicit choice.

```sh
./GlobeServer --bind 0.0.0.0 --advertise game.example.org --port 38765 --room rooms/baltic
```

The server writes the invitation to `rooms/baltic/invite.txt`. Send that file privately to the intended players. They can paste its contents into the game or pass the file directly.

```sh
./Globe --join-file /path/to/invite.txt
```

The advertised address must be reachable by the players on the selected TCP port. An invitation does not configure a firewall, create a relay or forward a router port. Prefer a shared private network for home hosting. The game has no public server browser or matchmaking service.

Use **Ctrl+C** for a clean shutdown. Restart with the same room directory to resume. Each directory is locked to one server process. Use a new directory for the next campaign. To host multiple campaigns at once, use different ports and directories.

## How a year works

- Each player has two orders. **Space** or **End turn** passes control, forfeiting any unused orders. The first power rotates each year.
- After every surviving player has passed, the AI powers act and the host resolves annual income, contracts, population and victory. An eliminated player can still watch.
- Select a human power's port to **Offer trade pact**. The offer costs 35 gold and one order. The other player can accept by selecting one of your ports and spending an order. An unaccepted offer can be withdrawn without a refund. AI pacts keep the solo rules.
- The host validates the seat, turn, order and journal revision. Players can inspect the world while waiting. The server checkpoints each accepted move and broadcasts the accepted history. This version has open information and no fog of war.
- A disconnected seat stays reserved. After eight seconds without a reply, the seat is marked away. If an absent power's turn lasts another minute while a living player is connected, it passes automatically. The server waits when all living players are away. A connected player can take as long as needed.

## Saves and access

The invitation contains a server public identity and a private room code. Do not post it publicly. The client uses ZeroMQ CURVE for transport. An invite grants admission to the lobby, and a separate local seat file lets a player return after the game starts. There is no external player account.

- Keep the server's `room.dat` private. It contains the host identity, seat data and campaign journal. In-game servers store rooms under `saves/hosted/`. Dedicated servers use `--room`.
- Back up `saves/online/` privately. Losing the seat file prevents reclaiming a reserved power. `saves/last-invite.txt` stores the last successful guest invitation. Online play leaves solo autosaves and F5/F9 slots alone.
- For two clients on the same computer, start one with `./Globe --profile 1 --multiplayer` and another with `./Globe --profile 2 --multiplayer`. Use the same profile when returning.
- Invite holders can join an open lobby. This is designed for trusted groups. The server does not include player moderation, account recovery, automatic NAT traversal or a public hosting service.

## Tests

`make test-server` runs the headless six-client and two-client tests on loopback. They check invalid invitations, occupied seats, ready gating, stale orders, turn rotation, trade consent, shared state, reconnection, exclusive room access and recovery after restarting the host. A six-human simulation also reaches the 1550 deadline.

`./Globe --validate --smoke` runs the Vulkan client with a local host and partner, then checks that the partner's market appears on the player's map. Local tests do not establish reachability from the public internet.
