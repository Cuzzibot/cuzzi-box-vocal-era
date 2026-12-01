# Licence key + trial: design (design only - nothing implemented, nothing bought)

Goal: let people try Cuzzi Box Vocal Era for free, then unlock it with a key, without hurting honest
users (no always-online check, no dongle, works in every DAW and offline studio) and without making
cracking trivial. This is a design for later; no code, accounts or services exist yet.

## Decisions to make first (need Ike)
* **JUCE licence:** a closed-source paid release needs a commercial JUCE licence (see
  `LICENSE-NOTES.md`). It is a purchase, so it needs Ike's explicit go-ahead. Alternative: release the
  source under AGPLv3 (then a key system is only a convenience, not protection).
* **Store / payment provider:** a merchant-of-record shop that also issues licence keys (handles VAT /
  sales tax). Compare fees before choosing; nothing has been signed up for.
* **Price and trial length** (suggestion below: 14-day full trial).

## User experience
1. **Trial:** fully working for 14 days from first launch on that computer. The nameplate shows
   "TRIAL 12 DAYS". No audio dropouts or noise during the trial (those ruin sessions and reviews).
2. **After the trial:** the plug-in still loads and **keeps the session sound** (projects never break),
   but the GUI shows an unlock screen, and the processing passes audio through **with a short silence
   gap every 60 s** until unlocked. Settings and presets remain editable and are saved, so unlocking later
   restores everything.
3. **Unlock:** paste the key (or drag the licence file onto the plug-in). Works offline. One key = up to
   3 computers of the same person.
4. **Deactivate / move:** "Deactivate this computer" in the ABOUT screen frees a seat (online), or the
   customer resets seats themselves in the store account.

## Licence format (offline verification)
* The store webhook calls our small licence service, which issues a **signed licence**:
  `payload = {product: "vocal-era", major: 1, email_hash, licence_id, seats: 3, issued}` +
  `signature = Ed25519(payload)`.
* The plug-in contains only the **public key** and verifies the signature locally
  (`juce::RSAKey` or a small Ed25519 implementation; no network needed).
* Optional online **activation** binds a seat to a machine ID (`juce::OnlineUnlockStatus` style:
  hashed `SystemStats::getUniqueDeviceID()`); the service returns a signed machine-bound token that is
  cached on disk. Offline machines: activation by a challenge/response file from another computer.
* Licence file location: the same per-user settings folder the plug-in already uses
  (`Cuzzi Box/VocalEra.settings` folder), readable by every format (VST3/AU/Standalone) so one unlock
  covers all of them.

## Trial bookkeeping
* First-run timestamp stored in two places (settings file + an OS-specific secondary location) with an
  HMAC so simple edits are detected. Clock rollback detection: remember the latest time seen.
* If the stored data is missing/corrupt: restart the trial once, then require a key. (Erring on the side
  of the user; determined crackers are not the target.)

## Code structure (when built)
* `Source/licensing/Licence.h/.cpp`: parse + verify licence, trial state; **message thread only**.
* The audio thread only reads one `std::atomic<int>` state (Licensed / Trial / Expired) - no file IO,
  no crypto, no allocation in `processBlock`.
* Expired state handling lives in one small function (gap generator) so it cannot affect the DSP.
* Unit tests: valid / tampered / wrong-product / expired keys, clock rollback, seat count.

## Not doing
* No iLok / dongles, no constant phone-home, no kernel drivers, no audio watermarking of user mixes.
* No collection of personal data in the plug-in; the email is only stored hashed in the licence.

## Open questions
* Upgrade policy (1.x free, 2.0 paid upgrade?).
* Education / reviewer NFR keys (same system, `seats: 1`, flag `nfr`).
