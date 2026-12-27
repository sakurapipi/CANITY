# Powered-exit aggregate test isolation follow-up

Frozen source / production object base: aaea669ad90ffdbdbbdba248d1a4dd451e905505.
Native test_runtime.exe --suite actors copied unchanged into an isolated temp profile reproduced the actual failure of line 1224.

The exit safety function was not altered. The previous test fixture initialized posX, posY and exitY only once, before four independent cases. In the first case the now-physical forced cover exit legitimately moves the player to a valid floor point. The next test case set exitX using the new player x, but left exitY as the original y. Instrumented original case 1: player (11.500,10.500), exit (12.000,12.500), actual distance 2.06155, powered; expectation 0.5 was invalid. This is not an exit-radius regression.

Reset the player's two coordinates and exitY at the beginning of each independent case. No production source changes, no reduced assertion scope, no change to actual forced cover exit. The original aggregate suite reproduced red; scratch re-link of the same production objects and test suite with only the per-case reset plus diagnostic printf yielded PASS (539 checks). Preserved boundaries: 0.50000 unpowered false, 0.50000 powered true, 1.41000 powered false, 1.39000 powered true, plus the original capture/interrupt/dodge assertions. Red and green logs are included.

Independent profile, WCG66, no visible window or game/save modifications.

Uninstrumented exact committed test source also passed the entire runtime actors suite (539 checks), linked to the frozen production objects. See patched-uninstrumented.txt (exit 0, SHA-256 f68efd826d5b6640f28d7c44db0ed9c4f9de4d8b8f70ec826f2be133f441c4eb).
