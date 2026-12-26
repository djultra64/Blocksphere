# RetroAchievements integration

## Scope

The experimental client uses the existing Tetrisphere set in Casual mode. See
the [policy for recompilations](https://docs.retroachievements.org/general/recomps-and-decomps)
and the [client guide](https://github.com/RetroAchievements/rcheevos/wiki/rc_client-integration).
Hardcore is disabled before authentication. The client identifies the validated
canonical image with the N64 hash routine and supplies the hash to the SDK.
There is no game ID or local achievement logic in the production client.

## Build

Use the usual private game inputs and CMake configuration. The live game
target builds rcheevos v12.5.0 at 1433173220a7eaede6a9ed7a18e94117be1821e0.
CMake can fetch this revision, or use a clean local Git checkout specified
with -DRCHEEVOS_ROOT=/path/to/rcheevos. The dependency and its license
are recorded separately from the project's existing generation tools.

Windows uses WinHTTP and Credential Manager. macOS uses system libcurl and Keychain. Linux requires pkg-config and
libcurl development files. Installing libsecret-1 development files at build
time enables Secret Service support. A missing or unavailable credential
store limits sign-in to the current session. Check runtime dependencies
before shipping a Linux package.

## Execution and privacy

The controller poll is a guest execution boundary. Each observed VI is
evaluated at most once. Guest reads use native word layout in the first
8 MiB of RDRAM. The render hook only reads the notification queue. Host
requests and credential operations run on a worker. SDK completions run
on the game side. The client does not connect until the player signs in
or a previously saved credential is restored. Automated controller and
trace sessions disable the client. The password stays out of guest memory,
settings, logs and saved credentials. Only an opted-in account name and
login token are saved in the OS store.

## Verification

Build achievements_test and run CTest with the achievements_offline and
achievements_restore filters. These link the real client to an in-process
service fixture. They cover rejected credentials, editing and cancellation,
session restore, token replacement, an N64 memory change, a single Casual
award, repeated VI suppression, paging and forgetting a login on sign-out.

On Windows x64, native review used the game's renderer and a test-only
replacement for network and credential services. In the synthetic set, a
guest menu transition triggered awards. The trophy, title change, updated
earned count, logout and navigation back to Graphics were observed. See
[the visual review](ui-design-supervision.md). Private fixtures, captures
and generated build inputs stay outside Git and the test package.

## Follow-up verification

- Use an authorized player account to verify the live server, reported set,
  existing unlocks, reconnect behavior, OS credential restoration and removal.
  Compare a known achievement with a reference emulator. Do not submit fake
  achievements or test data to the service.
- Check the last active device, physical prompts and confirm/cancel remaps
  on available Xbox, PlayStation and Switch controllers.
- Validate the macOS build kit, Keychain, Metal rendering and clean exit on both Intel and Apple Silicon hardware.
- The project owner has contacted RAdmin. Check for the unknown emulator warning when testing the live service.
