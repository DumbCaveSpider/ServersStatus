# v1.0.9

- Ported to Geode v6.0.0
- Migrated the hardcoded server check to the custom status list
- Added toggle to enable/disable the custom status checks
- Added per-server check toggles and global checks
- Pagination for lists over five servers
- Improved UI
- Added option to select the HTTP method for the custom status checks

# v1.0.8

- Ported to Geode v5.0.0
- Fixed the Scrollable area in Custom Status Popup not expanding properly
- Added option to disable the icon status when in a level
- Added Padding Icons setting to adjust the distance of the icon from the screen edges
- Improved web request handling
- Improved Custom Status UI
- Added Settings Listeners to automatically apply changes
- Added Status Code and Last Ping on Custom Status

# v1.0.7

- there heres an update....
- Fixed the use of inbuilt file system function in favor for geode utils (boring stuff)
- Tweak Custom Status UI

# v1.0.6

- Added Argon status check <co>(https://argon.globed.dev/)</c>
- Added custom services status checks <cg>(suggested by [BlueToadMaker](user:23859383))</c>
  - <cy>You can add/remove custom status checks</c>

# v1.0.5

- Removed Node ID since it's not needed
- Fixed the mod settings descriptions
- Attempted to fix the ZOrder bug

# v1.0.4

- Fixed a critical bug where close menu doesn't exist on mobile players, causing the game to crash on launch :panik:

# v1.0.3

- Changed the Boomlings status to check the most liked levels as an endpoint to determine if the server is up or down

# v1.0.2

- _i actually did something this time_
- Fixed the icon color logic, should now be:
  - <cg>Green if all services are up</c>
  - <co>Orange if one or more services are down</c>
  - <cr>Red if all services are down</c>
- Refresh Rate is default to **60** seconds
- Icon refreshes when the Status Popup is opened and when the status is checked
- Added option to toggle notifications when a service goes down
- Added option to customize the URL used for the Internet check
- Internal Internet check is now only visible by mobile users

# v1.0.1

- i did absolutely nothing

# v1.0.0

- [get wifi anywhere you go HOLD UP vine](https://www.youtube.com/watch?v=9p0pdiTOlzw)
