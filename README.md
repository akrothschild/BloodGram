# BloodGram 0.5.0 for Windows x64

[![Built with Blood](https://img.shields.io/badge/Built_with-Blood-cf1020)](https://blood-lang.org/) ![Windows x64](https://img.shields.io/badge/Windows-x64-2563eb) ![Electron free](https://img.shields.io/badge/Electron-free-238636)

BloodGram is an experimental, unofficial client using the Telegram API. It is independent of Telegram.

## Windows prerelease

Download the ZIP and SHA-256 checksum from [GitHub Releases](https://github.com/akrothschild/BloodGram/releases). Verify the archive and extract it to a writable folder. Before opening the app, run the following command in PowerShell inside the extracted folder.

```powershell
.\Setup-Media.ps1
```

This one-time setup downloads the pinned FFmpeg and NTgCalls builds from their upstream GitHub releases and checks both archives and binaries against SHA-256 hashes. No admin access is needed. Open **BloodGram.exe** after setup. The unsigned prerelease is intended for testing.

## Local build location

The release executable is in **release-media/BloodGram.exe**. Close the older dist version before launching this build. The two versions share one Windows profile. Keep the DLLs and ffmpeg.exe beside the new executable. Telegram Desktop is unnecessary. The app starts disconnected and has no built-in Telegram application identity.

## Sign in privately

1. Open BloodGram. Use **Get API credentials** to open [Telegram's app registration page](https://my.telegram.org/apps) in your browser. [Telegram's instructions](https://core.telegram.org/api/obtaining_api_id) describe the application registration process.
2. Enter your own API ID and hash in BloodGram and choose **Save and connect**. Enter authentication information only in the app or on Telegram's own site. Keep your login codes, QR images, app hash, session files and passwords private.
3. On your signed-in phone, open Telegram settings, then Devices, then Link Desktop Device. Scan the live QR code in the app. Alternatively choose **Use phone number** and enter an international number with the country code. Switching away from an active QR code restarts TDLib authorization. Follow any code, email or two-step password prompts.
4. On subsequent launches choose **Connect to Telegram** to reopen the saved session. Closing the window keeps the client running in the Windows notification area. Click the tray icon to restore the window. Right-click it and choose **Quit BloodGram** to disconnect and retain the saved session. If the tray icon cannot be created, closing the window exits. **Log out** requires a second click and asks Telegram to end this session.

If setup fails, restart and choose **Change API settings**. A failed database key unlock stops initialization. The app will not generate a replacement key over an existing database. Keep the same Windows account. Changing application credentials does not switch Telegram accounts.

## Messaging

- Use **All** or one of your synced Telegram folders. BloodGram preserves their names and order. Search by title within the selected list. Scroll the left pane and choose **Load more** for additional chats. Enter an @username and choose **Open** to look up that public chat. The **Saved Messages** button is at the bottom of the chat list.
- Select a conversation to load history. If Telegram initially returns just the latest cached message, BloodGram requests older messages automatically. Viewing the latest messages in a foreground chat can mark messages read. Scroll upward for older pages. **Search** queries the selected conversation. **Info** or **Profile** opens the side panel. Click a sender name to inspect their profile in a group.
- Use **Enter** in the message field or **Send** to send. **+** lets you attach a document, GIF, round video or sticker, or start a camera recording. **Reply** attaches a reference. **Clear** or Escape cancels an attachment, reply or edit. **Save** on supported incoming files opens a save dialog after download.
- Write a draft or attach media and choose **Schedule** beside Send. Enter a future date and time in your computer's local time zone using `YYYY-MM-DD HH:MM`, then confirm. Telegram handles delivery. Choose **Schedule** with an empty composer to see pending messages. The list is read-only.
- Choose **Auto-delete** or the active timer in the chat header. Confirm the new interval to change it for everyone in that chat, subject to Telegram permissions. Timer changes appear as centered notices. This does not change your account-wide default.
- Right-click a message for available actions, including editing your text, copying permitted text and requesting local deletion in private chats. Telegram can reject requests based on permissions. Check the conversation before manually retrying a failed send.

### Sponsored messages

BloodGram requests [Telegram sponsored messages](https://core.telegram.org/api/sponsored-messages) for channels and bots. Scroll past the newest channel post to see an available sponsored card. Bot ads appear above the conversation. Use the card menu for sponsor details or to report eligible ads. The app caches results for five minutes and sends view and click events to Telegram. External sites normally require confirmation. Telegram links to public chats and posts open in the client where supported. Some deep links, formatting and custom emoji decoration are unavailable.

## Folders, reactions, media and calls

- Choose **+** in the folder row, enter a folder name, select one or more chats, then choose **Create**. Click a folder tab to filter chats. Use **›** for more folders. Drag a chat onto a folder tab to add it, or open the chat header and choose **Add chat to folder**. These changes sync through Telegram. Right-click a folder tab and choose **Delete folder** to remove it across devices after confirmation. Chats and memberships are preserved.
- Click a profile photo or **Photos** to browse the available history with the mouse wheel or Prev and Next. Group and channel photos come from visible photo-change messages. Custom emoji statuses appear beside names, with a star fallback for Premium users.
- Click a ringed chat avatar for active stories, or **Stories** in a profile to see active and profile stories. A pink ring indicates unread stories. Telegram can show the poster that you viewed a story. Use the mouse wheel or Prev and Next to change stories, Replay for video, and Escape to close. Live streams, interactive overlays and posting stories are not supported.
- Choose **♡ +** under a message for standard reactions available through Telegram. Click a reaction chip to add or remove your own reaction. The client shows the first nine reaction types per message. Custom emoji counts use a placeholder. Paid reactions cannot be purchased.
- Choose **GIF** for saved GIFs or **Stickers** for recent, favorite and installed stickers. Select a tile, then press **Send**. Visible photos, stickers, GIFs, round videos and videos up to 60 seconds download automatically. Up to five visible animations or short videos loop silently. Click a video for sound or use **Play voice message** to listen and click again to stop.
- Right-click a message, choose **Forward**, click a destination in the chat list and confirm the recipient. Escape cancels the selection. Telegram can reject protected content. Forwarded channel photos display inline.
- Open a person's **Profile** and choose **Block user** or **Unblock user**. Confirm in the menu to change your Telegram block list.
- Use **+** to prepare a local GIF or video note. GIF conversions are silent and limited to 30 seconds. Round videos are cropped to a 384 × 384 square and limited to 60 seconds. A local sticker must already be a Telegram-compatible WebP, TGS or WebM file.
- To record, choose **+ → Record video note**, pick a camera and microphone, and confirm the recording. **Stop recording** ends capture. Review with **Preview**, then **Send** or **Clear**. You can also import an existing video if your devices are unavailable.
- **Voice call** appears on a callable user's profile. Confirm before placing a call. Incoming one-to-one voice calls have **Answer · mic** and **Decline** buttons in the sidebar. Mute and hang up from the same panel. This experimental build requests relay connections and uses the first microphone and speaker returned by NTgCalls. Live audio and device compatibility have not been verified.

## Data handling

The Windows LocalAppData known folder contains a BloodGram directory. The app stores the application settings in app.bin and a random database key in key.bin using current-user Windows DPAPI. The key is passed to TDLib for its database under db. Downloads under files, converted clips and recordings under outgoing, and copies saved elsewhere can be plaintext. Clear removes the draft from the composer. Locally prepared clips can remain on disk even if you never send them. Protect the whole directory and exclude it from shared backups. The app disables TDLib logging and shows error codes instead of raw responses. The client uses cloud chats. Secret chats are disabled.

## Verification and limits

Development checks used offline fixtures. Live story views, custom emoji, folder deletion, tray behavior, sponsored content, scheduled delivery, auto-delete changes, Telegram folder changes, reaction permissions, camera recording, microphone capture and live voice calls require separate verification. Unofficial-client account risk remains. Start with the chat list and use Saved Messages for a first private send.

The client targets personal messaging. Video calls, group calls, screen sharing, new account registration, purchase challenges, advanced channel administration and archive views are unsupported. Some media and service events appear as text labels. Unsupported authorization states are shown explicitly. This build is for local evaluation. Review Telegram's API terms, branding, data handling and all distribution licenses before sharing it.

## Build and test

Use PowerShell 7 from this folder. The restore script provisions project-local Blood and LLVM tools. The scripts use the existing VS 18 Build Tools MSVC 14.44.35207 toolset, VC143 CRT 14.44.35112, and Windows SDK 10.0.26100.0. Fresh LLVM extraction requires 7-Zip on PATH. Close the app before rebuilding.

```powershell
pwsh -NoProfile -File restore.ps1
pwsh -NoProfile -File build.ps1
pwsh -NoProfile -File measure.ps1
```

Restore checks hashes on downloaded archives and extracts dependencies inside the project. Build compiles the native bridge, runs Blood check, lint and tests, runs release-media/verify.exe from the client directory, and builds the release with the embedded icon. The offline checks use synthetic data, an isolated DPAPI fixture, hidden native controls and a TDLib worker that closes before sending any application parameters. Synthetic media fixtures cover MP4, GIF, WebP and TGS decoding, plus animation and round video conversion. Tests also check the NTgCalls protocol, call control requests, folders, profiles and reactions. Hidden layouts are written to .tools/welcome.png, .tools/chat.png, .tools/features.png and .tools/profile.png. The benchmark times process start through the hidden welcome frame, samples idle CPU over five seconds and lists loaded DLL paths. It skips profile access and network setup.

## Implementation and provenance

- Blood 0.0.26 defines the UI, event handling, requests and model in client. The Win32 bridge in native provides drawing, edit controls, file dialogs, DPAPI, local QR generation and one bounded 512-packet receive queue. The bridge resolves TDLib's JSON C exports from the executable directory at run time, so no TDLib import library is necessary.
- [TDLib](https://github.com/tdlib/td) through [tdlib.native.win-x64 1.8.72](https://www.nuget.org/packages/tdlib.native.win-x64/1.8.72) packaged by [ForNeVeR](https://github.com/ForNeVeR/tdlib.native), Boost Software License 1.0. The NuGet package includes OpenSSL and zlib binaries. The matching [schema](https://github.com/ForNeVeR/tdlib-versioned/blob/tdlib/v1.8.72/td/generate/scheme/td_api.tl) was used for request and update formats.
- [Nayuki QR generator v1.8.0](https://github.com/nayuki/QR-Code-generator/tree/v1.8.0/c) under MIT. Copyright and license are retained in the C source. The Microsoft VC runtime files come from the installed Visual Studio redistributable directory. The diamond is the BloodGram application icon.

- [NTgCalls 3.0.7](https://github.com/pytgcalls/ntgcalls/releases/tag/v3.0.7) supplies the Windows x64 voice engine, loaded on demand. The call integration consumes TDLib call states and signaling data. The C API is pinned in native/ntgcalls.h.
- [FFmpeg 9.1 essentials](https://www.gyan.dev/ffmpeg/builds/) handles media decoding, DirectShow recording and conversion. [rlottie](https://github.com/Samsung/rlottie) from the [rlottie-python 1.3.8](https://pypi.org/project/rlottie-python/1.3.8/) binary wheel renders TGS files without Python at runtime. [nlohmann/json 3.12.0](https://github.com/nlohmann/json/releases/tag/v3.12.0) is used for call and animation metadata. Restore verifies downloaded packages and stages license files in release-media.

## About the code

The [Blood client](client/) implements the interface and messaging logic. The [C++ bridge](native/bridge.cpp) connects it to Win32 and TDLib. PowerShell handles the build. GitHub’s language chart currently omits Blood files. Follow [Linguist #8427](https://github.com/github-linguist/linguist/pull/8427) for progress on recognition.
