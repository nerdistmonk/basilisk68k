# Tap networking and bridging

How to use a `tapN` device as the Mac's Ethernet interface (Ports tab, "Ethernet interface"), and how to bridge it onto your real network. For most people `slirp` is simpler: it gives the Mac internet access with no setup.

The emulator attaches to a tap device that already exists, so the Mac appears as a machine on that host interface (bridge it, route it, or use it for AppleTalk). No root and no script are needed to run the emulator; the tap only has to be created once, for your user.

## Making a tap

In the settings window, **Create tap** (next to the Ethernet interface) makes the next free `tapN`, owned by you, brings it up and selects it. **Delete tap** removes the selected tap, if it is one of yours. Both ask you to confirm, show the exact commands, and then run them through `pkexec`, so the system's polkit agent (a desktop one, or a terminal one such as polkit-tui-agent registered for your session) asks for the administrator password. If `pkexec` is not installed, you get a message with the commands to run yourself. If there is no agent, or the password is refused or cancelled, you get "Authorization was cancelled or refused" with pkexec's own message; then use the commands below. Both buttons need the `ip` command from iproute2; if it is missing you are told so instead of being asked for a password. Create tap is greyed out while the UDP tunnel is on, unless it is set to tunnel AppleTalk only.

By hand: `sudo ip tuntap add dev tap0 mode tap user $USER` and `sudo ip link set tap0 up`; remove it with `sudo ip tuntap del dev tap0 mode tap`.

Attaching to a tap that does not exist, belongs to someone else, or is already in use shows a warning and leaves Ethernet off. The Mac gets no network until the tap is up; the emulator prints a warning if it is down.

## Bridging

A tap on its own reaches nothing: the Mac cannot get to the internet, and Open Transport set to DHCP waits a minute or two at startup for an answer that never comes. To put the Mac on your real network, bridge the tap with your wired card, as below; the Mac then gets its address from your router like any other machine, so set its TCP/IP to DHCP.

Bridging only works with a wired card; Wi-Fi generally cannot be bridged. In the commands below, replace `enp3s0` with your wired card's name (`ip -br link` lists them). Your PC's own connection moves from the card to the bridge `br0`, so it drops for a few seconds and may get a different address. Use whichever of the two your system runs (`systemctl is-active NetworkManager systemd-networkd`); never both.

### NetworkManager (most desktops)

`Wired connection 1` is the name of your current wired connection (see `nmcli connection show`):

```
sudo nmcli connection add type bridge ifname br0 con-name br0 stp no
sudo nmcli connection add type ethernet ifname enp3s0 con-name br0-wired slave-type bridge master br0
sudo nmcli connection modify "Wired connection 1" connection.autoconnect no
sudo nmcli connection up br0-wired
```

NetworkManager does not add taps made by **Create tap** to the bridge. Add one with `sudo ip link set tap0 master br0`; repeat this whenever the tap is made again, for example after a reboot. Or let NetworkManager make a permanent tap that is always in the bridge, then choose it as the Ethernet interface:

```
sudo nmcli connection add type tun ifname tap0 con-name br0-tap0 mode tap owner $(id -u) slave-type bridge master br0
```

Remove that tap with `sudo nmcli connection delete br0-tap0`, not **Delete tap**. To undo the bridge: `sudo nmcli connection delete br0-wired br0`, then `sudo nmcli connection modify "Wired connection 1" connection.autoconnect yes` and `sudo nmcli connection up "Wired connection 1"`.

### systemd-networkd

Create these four files in `/etc/systemd/network/`:

```
# 05-br0.netdev
[NetDev]
Name=br0
Kind=bridge

# 05-br0.network
[Match]
Name=br0

[Network]
DHCP=yes

# 05-br0-wired.network
[Match]
Name=enp3s0

[Network]
Bridge=br0

# 05-br0-tap.network
[Match]
Name=tap*

[Network]
Bridge=br0
```

Then run `sudo networkctl reload` and `sudo networkctl reconfigure enp3s0`. Every tap, including those made by **Create tap**, joins the bridge by itself. networkd uses the first `.network` file, in name order, that matches a card, so the names start with `05-` to come before your existing file for the card (for example `20-wired.network`, or netplan's `10-netplan-*.network`); that file is left alone and takes over again when these are removed. To undo, delete the four files, run the same two commands, then `sudo ip link delete br0`.

### A spare card instead

If your PC has a second wired card it does not use, you can give that card to the Mac instead. A USB Ethernet adapter works too, which is also a way to bridge on a PC that otherwise has only Wi-Fi. Cable the card to your router. The bridge gets no address of its own, so your PC's own connection is never touched and does not drop. In the commands below, `enp4s0` is the spare card.

With NetworkManager, first check `nmcli connection show` for a connection the spare card already has (for example `Wired connection 2`). If there is one, turn its autoconnect off as above, so it cannot take the card back at boot. Then:

```
sudo nmcli connection add type bridge ifname br0 con-name br0 stp no ipv4.method disabled ipv6.method disabled
sudo nmcli connection add type ethernet ifname enp4s0 con-name br0-wired slave-type bridge master br0
sudo nmcli connection up br0-wired
```

Taps join the bridge as above. To undo: `sudo nmcli connection delete br0-wired br0`, then turn the old connection's autoconnect back on if you turned it off.

With systemd-networkd, use the four files above with two changes: `05-br0-wired.network` matches `Name=enp4s0`, and `05-br0.network` gives the bridge no address:

```
# 05-br0.network
[Match]
Name=br0

[Network]
LinkLocalAddressing=no
IPv6AcceptRA=no
```

Then run `sudo networkctl reload` and `sudo networkctl reconfigure enp4s0`. Undo as above, with `enp4s0` in the reconfigure command.
