using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Windows.Forms;

class PanelTests {
    static void Assert(bool cond, string msg) {
        if (!cond) throw new Exception("ASSERT FAILED: " + msg);
    }

    static void CheckCardLayout(Panel card, string cardName) {
        var children = new List<Control>();
        foreach (Control c in card.Controls) {
            // Skip header strip (at top y==1)
            if (c is Panel && c.Top <= 2 && c.Height <= 40) continue;
            children.Add(c);
            Assert(c.Left >= 4 && c.Top >= 37, cardName + " control out of top/left bounds: " + c.Name + " " + c.Bounds);
            Assert(c.Right <= card.Width - 4 && c.Bottom <= card.Height - 4,
                cardName + " control overflows card (" + card.Width + "x" + card.Height + "): " + c.GetType().Name + " " + c.Bounds);
        }
        for (int i = 0; i < children.Count; i++) {
            for (int j = i + 1; j < children.Count; j++) {
                Rectangle a = children[i].Bounds;
                Rectangle b = children[j].Bounds;
                if (a.IntersectsWith(b)) {
                    throw new Exception("OVERLAP in " + cardName + ": "
                        + children[i].GetType().Name + " " + a + " (" + children[i].Text + ") vs "
                        + children[j].GetType().Name + " " + b + " (" + children[j].Text + ")");
                }
            }
        }
    }

    static string BuildSampleUe4ssIni(string[] hookKeys, string initialVal) {
        var sb = new System.Text.StringBuilder();
        sb.Append("[General]\r\n");
        sb.Append("; Keep hot reload disabled\r\n");
        sb.Append("EnableHotReloadSystem = 0\r\n");
        sb.Append("\r\n");
        sb.Append("[Debug]\r\n");
        sb.Append("; Whether to enable the external UE4SS debug console.\r\n");
        sb.Append("ConsoleEnabled = " + initialVal + "\r\n");
        sb.Append("GuiConsoleEnabled = " + initialVal + " ; inline comment kept\r\n");
        sb.Append("GuiConsoleVisible = " + initialVal + "\r\n");
        sb.Append("GraphicsAPI = opengl\r\n");
        sb.Append("\r\n");
        sb.Append("[Hooks]\r\n");
        sb.Append("; Engine hooks comment preserved\r\n");
        sb.Append("HookLoadMap = 1\r\n");
        sb.Append("HookEngineTick = 1\r\n");
        sb.Append("HookLocalPlayerExec = 1\r\n");
        sb.Append("HookProcessConsoleExec = 1\r\n");
        sb.Append("EngineTickResolveMethod = Scan\r\n");
        foreach (string k in hookKeys) {
            if (k == "HookBeginPlay" || k == "HookEndPlay") {
                sb.Append(k + "  = " + initialVal + "\r\n");
            } else {
                sb.Append(k + " = " + initialVal + "\r\n");
            }
        }
        sb.Append("FExecVTableOffsetInLocalPlayer = 0x28\r\n");
        return sb.ToString();
    }

    [STAThread]
    static int Main(string[] args) {
        try {
            RunTests(args);
            return 0;
        } catch (Exception ex) {
            Console.WriteLine("FAIL: " + ex.GetType().FullName + ": " + ex.Message);
            Console.WriteLine(ex.StackTrace);
            return 1;
        }
    }

    static void RunTests(string[] args) {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        string root = args.Length > 0 ? args[0] : AppDomain.CurrentDomain.BaseDirectory;
        string shotDir = args.Length > 1 ? args[1] : root;
        Directory.CreateDirectory(root);
        Directory.CreateDirectory(shotDir);

        var f = typeof(FieldPanel);
        var flags = BindingFlags.NonPublic | BindingFlags.Instance;
        var sflags = BindingFlags.NonPublic | BindingFlags.Static;
        var debugKeys = (string[])f.GetField("Ue4ssDebugSectionKeys", sflags).GetValue(null);
        var hookKeys = (string[])f.GetField("Ue4ssHookSectionKeys", sflags).GetValue(null);

        // Prepare isolated temp UE4SS-settings.ini inside test root (NEVER touches real game config)
        string tempUe4ssIni = Path.Combine(root, "UE4SS-settings.ini");
        File.WriteAllText(tempUe4ssIni, BuildSampleUe4ssIni(hookKeys, "0"), new System.Text.UTF8Encoding(false));

        using (Form p = (Form)Activator.CreateInstance(f, flags, null, new object[] { root, false }, null)) {
            var tabs = (TabControl)f.GetField("tabs", flags).GetValue(p);
            var controls = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(p);
            var langBox = (ComboBox)f.GetField("langBox", flags).GetValue(p);
            var mode = (ComboBox)f.GetField("mode", flags).GetValue(p);
            var xNum = (NumericUpDown)f.GetField("x", flags).GetValue(p);
            var yNum = (NumericUpDown)f.GetField("y", flags).GetValue(p);
            var zNum = (NumericUpDown)f.GetField("z", flags).GetValue(p);
            var yawNum = (NumericUpDown)f.GetField("angle", flags).GetValue(p);
            var spawnBtn = (Button)f.GetField("spawn", flags).GetValue(p);
            var modelCb = (ComboBox)f.GetField("model", flags).GetValue(p);
            var sideCb = (ComboBox)f.GetField("side", flags).GetValue(p);
            var chkUe4ssDebug = (CheckBox)f.GetField("chkUe4ssDebug", flags).GetValue(p);
            var fireRateBar = (TrackBar)f.GetField("fireRateBar", flags).GetValue(p);
            var screenPctBar = (TrackBar)f.GetField("screenPctBar", flags).GetValue(p);
            var screenPctValLbl = (Label)f.GetField("screenPctValLbl", flags).GetValue(p);
            var ue4ssDebugHintLbl = (Label)f.GetField("ue4ssDebugHintLbl", flags).GetValue(p);
            var btnMapAllOn = (Button)f.GetField("btnMapAllOn", flags).GetValue(p);
            var btnMapAllOff = (Button)f.GetField("btnMapAllOff", flags).GetValue(p);
            var btnClearTanks = (Button)f.GetField("btnClearTanks", flags).GetValue(p);
            var friendlyVehicleTitle = f.GetMethod("FriendlyVehicleTitle", flags);
            var translateMethod = f.GetMethod("translate", flags);
            Assert(btnMapAllOn != null && btnMapAllOff != null, "Missing Map Intel one-click All-On/All-Off buttons");
            Assert(btnClearTanks != null, "Missing Delete All Tanks button (btnClearTanks)");
            Assert(!btnClearTanks.Enabled, "btnClearTanks must be disabled before match session connects");
            Assert(friendlyVehicleTitle != null, "Missing FriendlyVehicleTitle method");
            Assert(translateMethod != null, "Missing translate method");
            Assert(!controls.ContainsKey("AxisAllMG42"), "AxisAllMG42 toggle must NOT exist per R20 scope update");

            p.ShowInTaskbar = false;
            p.Opacity = 0;
            p.Show();
            Application.DoEvents();

            // 1. Verify all 7 existing + 5 new Armor controls exist with exact defaults & bounds
            string[] existingArmorKeys = { "TanksEnabled", "Armor", "TankRange", "TankSpawnDist", "ArmorBalance", "BalanceScore", "FastSeat" };
            foreach (var k in existingArmorKeys) Assert(controls.ContainsKey(k), "Missing existing control: " + k);

            var cIgnore = (CheckBox)controls["TankIgnoreArmor"];
            Assert(!cIgnore.Checked, "TankIgnoreArmor default must be false");

            var cTier = (ComboBox)controls["TankTier"];
            Assert(cTier.Items.Count == 7 && cTier.SelectedIndex == 0, "TankTier must have 7 items (0..6) default 0");

            var cRespawn = (NumericUpDown)controls["TankRespawnSec"];
            Assert(cRespawn.Minimum == 15 && cRespawn.Maximum == 600 && cRespawn.Value == 120 && cRespawn.Increment == 15,
                "TankRespawnSec bounds/default mismatch");

            var cMaxTeam = (NumericUpDown)controls["MaxTanksPerTeam"];
            Assert(cMaxTeam.Minimum == 0 && cMaxTeam.Maximum == 8 && cMaxTeam.Value == 2 && cMaxTeam.Increment == 1,
                "MaxTanksPerTeam bounds/default mismatch");

            var cMaxGlobal = (NumericUpDown)controls["MaxTanksGlobal"];
            Assert(cMaxGlobal.Minimum == 0 && cMaxGlobal.Maximum == 12 && cMaxGlobal.Value == 4 && cMaxGlobal.Increment == 1,
                "MaxTanksGlobal bounds/default mismatch");

            var cTanksEnabled = (CheckBox)controls["TanksEnabled"];
            var cArmorBalance = (CheckBox)controls["ArmorBalance"];
            var cBalanceScore = (NumericUpDown)controls["BalanceScore"];
            Assert(cTanksEnabled.Checked == true, "TanksEnabled default must be true");
            Assert(cArmorBalance.Checked == true, "ArmorBalance default must be true");
            Assert(cBalanceScore.Minimum == 3 && cBalanceScore.Maximum == 12 && cBalanceScore.Value == 6 && cBalanceScore.Increment == 1,
                "BalanceScore bounds/default mismatch");

            var cCmdMaxStrikes = (NumericUpDown)controls["CmdMaxStrikes"];
            Assert(cCmdMaxStrikes.Minimum == 1 && cCmdMaxStrikes.Maximum == 50 && cCmdMaxStrikes.Value == 5 && cCmdMaxStrikes.Increment == 1,
                "CmdMaxStrikes bounds/default mismatch (expected 1..50 default 5 inc 1)");

            // 1b. Verify new Performance tab controls & defaults
            var cPerfProfile = (ComboBox)controls["PerfProfile"];
            var cScreenPct = (NumericUpDown)controls["PerfScreenPct"];
            var cMapIconCull = (CheckBox)controls["PerfMapIconCull"];
            var cFarMarkerCull = (CheckBox)controls["PerfFarMarkerCull"];
            Assert(cScreenPct.Minimum == 50 && cScreenPct.Maximum == 100 && cScreenPct.Value == 100 && cScreenPct.Increment == 5,
                "PerfScreenPct bounds/default mismatch");
            Assert(screenPctBar.Minimum == 50 && screenPctBar.Maximum == 100 && screenPctBar.Value == 100,
                "PerfScreenPct TrackBar mismatch");
            Assert(screenPctValLbl.Text.Contains("100%"), "PerfScreenPct live label default mismatch: " + screenPctValLbl.Text);
            Assert(cMapIconCull.Checked == true, "PerfMapIconCull default must be true (1)");
            Assert(cFarMarkerCull.Checked == false, "PerfFarMarkerCull default must be false (0)");
            Assert(chkUe4ssDebug.Enabled == true && chkUe4ssDebug.Checked == false,
                "UE4SS Debug checkbox must be enabled and unchecked for default perf UE4SS-settings.ini");

            // 1c. Verify Match Infantry (Difficulty, BotFireRate, AutoBurstInterval, BotHealth, BotAmmo, AtAmmo) & Timers controls
            var cDifficulty = (NumericUpDown)controls["Difficulty"];
            var cBotFireRate = (NumericUpDown)controls["BotFireRate"];
            var cAutoBurst = (ComboBox)controls["AutoBurstInterval"];
            var cBotHealth = (NumericUpDown)controls["BotHealth"];
            var cBotAmmo = (ComboBox)controls["BotAmmo"];
            var cAtAmmo = (ComboBox)controls["AtAmmo"];
            Assert(cBotFireRate.Minimum == 25 && cBotFireRate.Maximum == 300 && cBotFireRate.Value == 100 && cBotFireRate.Increment == 25,
                "BotFireRate NumericUpDown bounds/default mismatch");
            Assert(fireRateBar.Minimum == 25 && fireRateBar.Maximum == 300 && fireRateBar.Value == 100 &&
                   fireRateBar.TickFrequency == 25 && fireRateBar.SmallChange == 25 && fireRateBar.LargeChange == 25,
                "BotFireRate TrackBar bounds/ticks/default mismatch");
            Assert(cAutoBurst.Items.Count == 11 && cAutoBurst.SelectedIndex == 4,
                "AutoBurstInterval must have 11 items (0..10) default 4, got count=" + cAutoBurst.Items.Count + " idx=" + cAutoBurst.SelectedIndex);
            Assert(cBotFireRate.Top > cDifficulty.Bottom && cAutoBurst.Top > fireRateBar.Bottom && cBotHealth.Top > cAutoBurst.Bottom,
                "BotFireRate and AutoBurstInterval must sit cleanly between Difficulty and BotHealth");
            // Verify TrackBar <-> NumericUpDown sync and clean snap-to-25 on Scroll
            fireRateBar.Value = 175;
            Application.DoEvents();
            Assert(cBotFireRate.Value == 175, "BotFireRate TrackBar -> NumericUpDown sync failed, got " + cBotFireRate.Value);
            cBotFireRate.Value = 225;
            Application.DoEvents();
            Assert(fireRateBar.Value == 225, "BotFireRate NumericUpDown -> TrackBar sync failed, got " + fireRateBar.Value);
            var onScroll = typeof(TrackBar).GetMethod("OnScroll", BindingFlags.NonPublic | BindingFlags.Instance);
            Assert(onScroll != null, "Could not reflect TrackBar.OnScroll");
            fireRateBar.Value = 138;
            onScroll.Invoke(fireRateBar, new object[] { EventArgs.Empty });
            Assert(fireRateBar.Value == 150 && cBotFireRate.Value == 150,
                "BotFireRate scroll snap (138->150) failed: bar=" + fireRateBar.Value + " num=" + cBotFireRate.Value);
            fireRateBar.Value = 137;
            onScroll.Invoke(fireRateBar, new object[] { EventArgs.Empty });
            Assert(fireRateBar.Value == 125 && cBotFireRate.Value == 125,
                "BotFireRate scroll snap (137->125) failed: bar=" + fireRateBar.Value + " num=" + cBotFireRate.Value);
            cBotFireRate.Value = 100;
            Application.DoEvents();
            Assert(fireRateBar.Value == 100, "BotFireRate restore to 100 failed");

            Assert(cBotHealth.Top == 291, "BotHealth expected at y=291, got " + cBotHealth.Top);
            Assert(cBotAmmo.Items.Count == 3 && cBotAmmo.SelectedIndex == 1,
                "BotAmmo must have 3 items (0/1/2) default 1, got count=" + cBotAmmo.Items.Count + " idx=" + cBotAmmo.SelectedIndex);
            Assert(cAtAmmo.Items.Count == 3 && cAtAmmo.SelectedIndex == 1,
                "AtAmmo must have 3 items (0/1/2) default 1, got count=" + cAtAmmo.Items.Count + " idx=" + cAtAmmo.SelectedIndex);
            Assert(cBotAmmo.Top == 346 && cBotAmmo.Bottom <= 374, "BotAmmo ComboBox bounds unexpected: " + cBotAmmo.Bounds);
            Assert(cAtAmmo.Top == 402 && cAtAmmo.Bottom <= 430, "AtAmmo ComboBox bounds unexpected: " + cAtAmmo.Bounds);

            var cWarfare = (NumericUpDown)controls["Warfare"];
            var cOffensive = (NumericUpDown)controls["Offensive"];
            var cSkirmish = (NumericUpDown)controls["Skirmish"];
            var cCapture = (NumericUpDown)controls["Capture"];
            var cBotRespawn = (NumericUpDown)controls["BotRespawn"];
            var cOffFlankGR = (CheckBox)controls["OffFlankGR"];
            var cOffFlankGRSec = (NumericUpDown)controls["OffFlankGRSec"];
            Assert(cWarfare.Minimum == 0 && cWarfare.Maximum == 360 && cWarfare.Value == 0 && cWarfare.Increment == 5,
                "Warfare bounds/default mismatch");
            Assert(cOffensive.Minimum == 0 && cOffensive.Maximum == 180 && cOffensive.Value == 0 && cOffensive.Increment == 5,
                "Offensive bounds/default mismatch");
            Assert(cSkirmish.Minimum == 0 && cSkirmish.Maximum == 180 && cSkirmish.Value == 0 && cSkirmish.Increment == 5,
                "Skirmish bounds/default mismatch");
            Assert(cCapture.Minimum == 0 && cCapture.Maximum == 900 && cCapture.Value == 0 && cCapture.Increment == 5,
                "Capture bounds/default mismatch");
            Assert(cBotRespawn.Minimum == 1 && cBotRespawn.Maximum == 60 && cBotRespawn.Value == 5 && cBotRespawn.Increment == 1,
                "BotRespawn bounds/default mismatch");
            Assert(cOffFlankGR.Checked == true, "OffFlankGR default must be true");
            Assert(cOffFlankGRSec.Minimum == 30 && cOffFlankGRSec.Maximum == 900 && cOffFlankGRSec.Value == 300 && cOffFlankGRSec.Increment == 15,
                "OffFlankGRSec bounds/default mismatch (expected 30..900 default 300 inc 15)");
            Assert(cOffFlankGRSec.Enabled == true, "OffFlankGRSec must be enabled when OffFlankGR is checked");
            cOffFlankGR.Checked = false;
            Application.DoEvents();
            Assert(cOffFlankGRSec.Enabled == false, "OffFlankGRSec must disable when OffFlankGR is unchecked");
            cOffFlankGR.Checked = true;
            Application.DoEvents();
            Assert(cOffFlankGRSec.Enabled == true, "OffFlankGRSec must re-enable when OffFlankGR is checked");

            // 1d. Verify Tactical Map Intel controls & defaults (MapEnemyInfantry + Vehicles + Spawns)
            var cMapInf = (CheckBox)controls["MapEnemyInfantry"];
            var cMapVeh = (CheckBox)controls["MapEnemyVehicles"];
            var cMapSpawns = (CheckBox)controls["MapEnemySpawns"];
            Assert(cMapInf.Checked == true, "MapEnemyInfantry default must be true (1)");
            Assert(cMapVeh.Checked == true, "MapEnemyVehicles default must be true (1)");
            Assert(cMapSpawns.Checked == true, "MapEnemySpawns default must be true (1)");

            // 2. Verify zero overlap & zero overflow inside ALL tab cards (Match, Armor, Player/MapIntel, Uniform, Performance, Spawner)
            var matchTab = tabs.TabPages[0];
            tabs.SelectedIndex = 0;
            Application.DoEvents();
            int matchCards = 0;
            Panel infantryCard = null;
            Panel timerCard = null;
            foreach (Control c in matchTab.Controls) {
                if (c is Panel) {
                    CheckCardLayout((Panel)c, "MatchCard#" + matchCards);
                    if (matchCards == 0) infantryCard = (Panel)c;
                    if (matchCards == 1) timerCard = (Panel)c;
                    matchCards++;
                }
            }
            Assert(matchCards == 2 && infantryCard != null && timerCard != null, "Expected 2 cards in Match tab");
            Assert(infantryCard.Width == 424 && infantryCard.Height == 452,
                "Expected hdrInfantry card 424x452, got " + infantryCard.Size);
            Assert(infantryCard.Height - cAtAmmo.Bottom >= 24,
                "Expected >=24px bottom margin in hdrInfantry, got " + (infantryCard.Height - cAtAmmo.Bottom));
            Assert(timerCard.Height == 452, "Expected hdrTimers card height 452, got " + timerCard.Height);

            var armorTab = tabs.TabPages[1];
            tabs.SelectedIndex = 1;
            Application.DoEvents();
            int cardIdx = 0;
            Panel armorLeftCard = null;
            Panel aiCmdCard = null;
            foreach (Control c in armorTab.Controls) {
                if (c is Panel) {
                    CheckCardLayout((Panel)c, "ArmorCard#" + cardIdx);
                    if (cardIdx == 0) armorLeftCard = (Panel)c;
                    if (cardIdx == 1) aiCmdCard = (Panel)c;
                    cardIdx++;
                }
            }
            Assert(cardIdx == 2 && armorLeftCard != null && aiCmdCard != null, "Expected 2 cards in Armor tab");

            var playerTab = tabs.TabPages[2];
            tabs.SelectedIndex = 2;
            Application.DoEvents();
            int playerCards = 0;
            Panel playerLeftCard = null;
            Panel mapIntelCard = null;
            foreach (Control c in playerTab.Controls) {
                if (c is Panel) {
                    CheckCardLayout((Panel)c, "PlayerCard#" + playerCards);
                    if (playerCards == 0) playerLeftCard = (Panel)c;
                    if (playerCards == 1) mapIntelCard = (Panel)c;
                    playerCards++;
                }
            }
            Assert(playerCards == 2 && playerLeftCard != null && mapIntelCard != null, "Expected 2 cards in Player/MapIntel tab");
            Assert(mapIntelCard.Width == 424 && mapIntelCard.Height == 452,
                "Expected hdrMap card 424x452, got " + mapIntelCard.Size);

            var uniformTab = tabs.TabPages[3];
            tabs.SelectedIndex = 3;
            Application.DoEvents();
            int uniformCards = 0;
            foreach (Control c in uniformTab.Controls) {
                if (c is Panel) CheckCardLayout((Panel)c, "UniformCard#" + (uniformCards++));
            }
            Assert(uniformCards == 3, "Expected 3 cards in Uniform tab");

            var perfTab = tabs.TabPages[4];
            tabs.SelectedIndex = 4;
            Application.DoEvents();
            int perfCards = 0;
            foreach (Control c in perfTab.Controls) {
                if (c is Panel) CheckCardLayout((Panel)c, "PerfCard#" + (perfCards++));
            }
            Assert(perfCards == 3, "Expected 3 cards in Performance tab");

            var spawnTab = tabs.TabPages[5];
            tabs.SelectedIndex = 5;
            Application.DoEvents();
            int spawnCards = 0;
            foreach (Control c in spawnTab.Controls) {
                if (c is Panel) CheckCardLayout((Panel)c, "SpawnCard#" + (spawnCards++));
            }
            Assert(spawnCards == 2, "Expected 2 cards in Spawner tab");

            var scoreTabPage = tabs.TabPages[6];
            tabs.SelectedIndex = 6;
            Application.DoEvents();
            var scoreChildren = new List<Control>();
            foreach (Control sc in scoreTabPage.Controls) {
                Assert(sc.Left >= 4 && sc.Top >= 4 && sc.Right <= scoreTabPage.ClientSize.Width - 4 && sc.Bottom <= scoreTabPage.ClientSize.Height - 4,
                    "ScoreTab control out of bounds: " + sc.GetType().Name + " " + sc.Bounds + " in " + scoreTabPage.ClientSize);
                scoreChildren.Add(sc);
            }
            for (int si = 0; si < scoreChildren.Count; si++) {
                for (int sj = si + 1; sj < scoreChildren.Count; sj++) {
                    Assert(!scoreChildren[si].Bounds.IntersectsWith(scoreChildren[sj].Bounds),
                        "OVERLAP in ScoreTab: " + scoreChildren[si].Bounds + " vs " + scoreChildren[sj].Bounds);
                }
            }
            Assert(tabs.TabCount == 7, "Expected 7 tabs total, got " + tabs.TabCount);

            // 3. Verify all 8 languages have 7 TankTier items, 5 spawnModeItems, valid Perf/UE4SS labels,
            //    and valid Match Infantry (including BotFireRate) & Timers labels/tips with 0 clipping across all 8 languages
            var tMethod = f.GetMethod("T", flags);
            string[] timerLocKeys = {
                "lblBotFireRate", "tipBotFireRate",
                "lblAutoBurst", "autoBurstItems", "tipAutoBurst",
                "lblBotAmmo", "botAmmoItems", "tipBotAmmo",
                "lblAtAmmo", "atAmmoItems", "tipAtAmmo",
                "lblWarfare", "lblOffensive", "lblSkirmish", "lblCapture", "lblBotRespawn", "lblOffFlankGR", "tipOffFlankGR",
                "lblOffFlankGRSec", "tipOffFlankGRSec",
                "tipWarfare", "tipOffensive", "tipSkirmish", "tipCapture", "timerHint",
                "btnClearTanks", "tipClearTanks", "cmdCleared",
                "lblCmdMaxStrikes", "tipCmdMaxStrikes",
                "lblMapInf", "tipMapInf", "lblMapVeh", "tipMapVeh", "lblMapSpawns", "tipMapSpawns",
                "btnMapAllOn", "btnMapAllOff", "tipMapQuickAll", "mapHint",
                "tipUe4ssDebug", "ue4ssDebugHint"
            };
            var seenLblOff = new HashSet<string>();
            var seenLblBotAmmo = new HashSet<string>();
            var seenBotAmmoItems = new HashSet<string>();
            var seenLblBotFireRate = new HashSet<string>();
            var seenLblAutoBurst = new HashSet<string>();
            var seenAutoBurstItems = new HashSet<string>();
            var seenBtnClearTanks = new HashSet<string>();
            var seenCmdCleared = new HashSet<string>();
            var seenLblCmdMaxStrikes = new HashSet<string>();
            var seenLblOffFlankGRSec = new HashSet<string>();
            var seenLblMapInf = new HashSet<string>();
            var seenBtnMapAllOn = new HashSet<string>();
            var seenBtnMapAllOff = new HashSet<string>();
            int comboUsableW = cBotAmmo.Width - SystemInformation.VerticalScrollBarWidth - 8;
            int burstComboUsableW = cAutoBurst.Width - SystemInformation.VerticalScrollBarWidth - 8;
            for (int li = 0; li < langBox.Items.Count; li++) {
                langBox.SelectedIndex = li;
                Application.DoEvents();
                Assert(cAutoBurst.Items.Count == 11, "AutoBurstInterval item count != 11 for langIdx=" + li);
                Assert(cBotAmmo.Items.Count == 3, "BotAmmo item count != 3 for langIdx=" + li);
                Assert(cAtAmmo.Items.Count == 3, "AtAmmo item count != 3 for langIdx=" + li);
                Assert(cTier.Items.Count == 7, "TankTier item count != 7 for langIdx=" + li);
                Assert(mode.Items.Count == 5, "spawnModeItems count != 5 for langIdx=" + li);
                Assert(screenPctValLbl.Text.Contains("100%"), "screenPctValLbl missing 100% for langIdx=" + li);
                foreach (string lk in timerLocKeys) {
                    string val = (string)tMethod.Invoke(p, new object[] { lk });
                    Assert(!string.IsNullOrEmpty(val) && val != lk, "Missing localization for " + lk + " langIdx=" + li);
                }
                string clearedReply = (string)translateMethod.Invoke(p, new object[] { "CLEARED 3" });
                string expectedClearedPrefix = (string)tMethod.Invoke(p, new object[] { "cmdCleared" });
                Assert(clearedReply.StartsWith(expectedClearedPrefix) && clearedReply.Contains("3"),
                    "translate('CLEARED 3') mismatch for langIdx=" + li + ": " + clearedReply);
                string ueTip = (string)tMethod.Invoke(p, new object[] { "tipUe4ssDebug" });
                Assert(ueTip.Contains("Alt+Z") && ueTip.Contains("OpenGL") && ueTip.Contains("UE4SS.log") && ueTip.Contains("HLLBotFix.log"),
                    "tipUe4ssDebug missing required NVIDIA Alt+Z / OpenGL / log guidance for langIdx=" + li);
                Assert(ue4ssDebugHintLbl.Text.Contains("Alt+Z"),
                    "ue4ssDebugHint missing Alt+Z note for langIdx=" + li);
                Size ueHintSz = TextRenderer.MeasureText(ue4ssDebugHintLbl.Text, ue4ssDebugHintLbl.Font,
                    new Size(ue4ssDebugHintLbl.Width, int.MaxValue), TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                Assert(ueHintSz.Height <= ue4ssDebugHintLbl.Height,
                    "ue4ssDebugHintLbl clipped in langIdx=" + li + " measuredH=" + ueHintSz.Height + " boxH=" + ue4ssDebugHintLbl.Height + " text=" + ue4ssDebugHintLbl.Text);

                seenLblOff.Add((string)tMethod.Invoke(p, new object[] { "lblOffensive" }));
                seenLblBotAmmo.Add((string)tMethod.Invoke(p, new object[] { "lblBotAmmo" }));
                seenBotAmmoItems.Add((string)tMethod.Invoke(p, new object[] { "botAmmoItems" }));
                seenLblBotFireRate.Add((string)tMethod.Invoke(p, new object[] { "lblBotFireRate" }));
                seenLblAutoBurst.Add((string)tMethod.Invoke(p, new object[] { "lblAutoBurst" }));
                seenAutoBurstItems.Add((string)tMethod.Invoke(p, new object[] { "autoBurstItems" }));
                seenBtnClearTanks.Add((string)tMethod.Invoke(p, new object[] { "btnClearTanks" }));
                seenCmdCleared.Add(expectedClearedPrefix);
                string lblMaxStr = (string)tMethod.Invoke(p, new object[] { "lblCmdMaxStrikes" });
                string tipMaxStr = (string)tMethod.Invoke(p, new object[] { "tipCmdMaxStrikes" });
                Assert(!lblMaxStr.Contains("1-10") && !lblMaxStr.Contains("1~10") && !lblMaxStr.Contains("1\u201310") && !lblMaxStr.Contains("1\u301c10"),
                    "lblCmdMaxStrikes still references 1-10 in langIdx=" + li + ": " + lblMaxStr);
                Assert(!tipMaxStr.Contains("1-10") && !tipMaxStr.Contains("1~10") && !tipMaxStr.Contains("1\u201310") && !tipMaxStr.Contains("1\u301c10"),
                    "tipCmdMaxStrikes still references 1-10 in langIdx=" + li + ": " + tipMaxStr);
                Assert(tipMaxStr.Contains("50"), "tipCmdMaxStrikes missing upper bound 50 in langIdx=" + li + ": " + tipMaxStr);
                string tipFlankSec = (string)tMethod.Invoke(p, new object[] { "tipOffFlankGRSec" });
                Assert(tipFlankSec.Contains("30") && tipFlankSec.Contains("900") && tipFlankSec.Contains("300"),
                    "tipOffFlankGRSec missing 30/900/300 details in langIdx=" + li + ": " + tipFlankSec);
                seenLblCmdMaxStrikes.Add(lblMaxStr);
                seenLblOffFlankGRSec.Add((string)tMethod.Invoke(p, new object[] { "lblOffFlankGRSec" }));
                seenLblMapInf.Add((string)tMethod.Invoke(p, new object[] { "lblMapInf" }));
                seenBtnMapAllOn.Add((string)tMethod.Invoke(p, new object[] { "btnMapAllOn" }));
                seenBtnMapAllOff.Add((string)tMethod.Invoke(p, new object[] { "btnMapAllOff" }));

                // Check Armor & AI Commander cards layout & zero text clipping across all 8 languages
                CheckCardLayout(armorLeftCard, "ArmorLeftCard_lang" + li);
                CheckCardLayout(aiCmdCard, "AiCmdCard_lang" + li);
                foreach (Control ac in armorLeftCard.Controls) {
                    if (ac is Button) {
                        Size measured = TextRenderer.MeasureText(ac.Text, ac.Font,
                            new Size(int.MaxValue, int.MaxValue), TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(measured.Width <= ac.Width - 12,
                            "Button text clipped in hdrArmor langIdx=" + li + " text='" + ac.Text + "' measuredW=" + measured.Width + " usableW=" + (ac.Width - 12));
                    } else if (ac is CheckBox) {
                        Size measured = TextRenderer.MeasureText(ac.Text, ac.Font,
                            new Size(int.MaxValue, int.MaxValue), TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(measured.Width <= ac.Width - 22,
                            "CheckBox text clipped in hdrArmor langIdx=" + li + " text='" + ac.Text + "' measuredW=" + measured.Width + " usableW=" + (ac.Width - 22));
                    }
                }
                foreach (Control cc in aiCmdCard.Controls) {
                    if (cc is Label && cc.Text != "?" && cc.Width >= 100) {
                        Size measured = TextRenderer.MeasureText(cc.Text, cc.Font,
                            new Size(int.MaxValue, int.MaxValue), TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(measured.Width <= cc.Width,
                            "Label text clipped in hdrAiCmd langIdx=" + li + " text='" + cc.Text + "' measuredW=" + measured.Width + " boxW=" + cc.Width);
                    }
                }

                // Check Player / MapIntel card layout & verify zero clipping on checkboxes, buttons, and mapHint
                CheckCardLayout(playerLeftCard, "PlayerLeftCard_lang" + li);
                CheckCardLayout(mapIntelCard, "MapIntelCard_lang" + li);
                foreach (Control mc in mapIntelCard.Controls) {
                    if (mc is Label && mc.Text != "?" && mc.Width >= 200) {
                        Size measured = TextRenderer.MeasureText(mc.Text, mc.Font,
                            new Size(mc.Width, int.MaxValue), TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                        Assert(measured.Height <= mc.Height,
                            "Text clipped in hdrMap langIdx=" + li + " label=" + mc.Text.Substring(0, Math.Min(30, mc.Text.Length))
                            + " measuredH=" + measured.Height + " boxH=" + mc.Height);
                    } else if (mc is CheckBox) {
                        Size measured = TextRenderer.MeasureText(mc.Text, mc.Font,
                            new Size(int.MaxValue, int.MaxValue), TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(measured.Width <= mc.Width - 22,
                            "CheckBox text clipped in hdrMap langIdx=" + li + " text='" + mc.Text + "' measuredW=" + measured.Width + " usableW=" + (mc.Width - 22));
                    } else if (mc is Button) {
                        Size measured = TextRenderer.MeasureText(mc.Text, mc.Font,
                            new Size(int.MaxValue, int.MaxValue), TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(measured.Width <= mc.Width - 12,
                            "Button text clipped in hdrMap langIdx=" + li + " text='" + mc.Text + "' measuredW=" + measured.Width + " usableW=" + (mc.Width - 12));
                    }
                }
                // Check Panther naming consistency on zh-CN, zh-TW, and en
                if (li == 0) {
                    string pMax = (string)friendlyVehicleTitle.Invoke(p, new object[] { "bp_panther_max_c", "tank", "1" });
                    string pWin = (string)friendlyVehicleTitle.Invoke(p, new object[] { "bp_pantherwinter_max_c", "tank", "1" });
                    string pNa = (string)friendlyVehicleTitle.Invoke(p, new object[] { "bp_panther_na_c", "tank", "1" });
                    string pLeg = (string)friendlyVehicleTitle.Invoke(p, new object[] { "bp_panther6_c", "tank", "1" });
                    Assert(pMax == "[德] 黑豹坦克  ·  bp_panther_max_c", "zh-CN bp_panther_max_c mismatch: " + pMax);
                    Assert(pWin == "[德] 黑豹坦克(冬季)  ·  bp_pantherwinter_max_c", "zh-CN bp_pantherwinter_max_c mismatch: " + pWin);
                    Assert(pNa == "[德] 黑豹坦克(北非)  ·  bp_panther_na_c", "zh-CN bp_panther_na_c mismatch: " + pNa);
                    Assert(pLeg == "[德] 黑豹坦克（旧版）  ·  bp_panther6_c", "zh-CN bp_panther6_c legacy tag mismatch: " + pLeg);
                } else if (li == 1) {
                    string pLegTw = (string)friendlyVehicleTitle.Invoke(p, new object[] { "bp_panther6_c", "tank", "1" });
                    Assert(pLegTw == "[德] 黑豹坦克（舊版）  ·  bp_panther6_c", "zh-TW bp_panther6_c legacy tag mismatch: " + pLegTw);
                } else if (li == 2) {
                    string pMaxEn = (string)friendlyVehicleTitle.Invoke(p, new object[] { "bp_panther_max_c", "tank", "1" });
                    string pLegEn = (string)friendlyVehicleTitle.Invoke(p, new object[] { "bp_panther6_c", "tank", "1" });
                    Assert(pMaxEn == "[GER] Panther Medium  ·  bp_panther_max_c", "en bp_panther_max_c mismatch: " + pMaxEn);
                    Assert(pLegEn == "[GER] Panther Medium (Legacy)  ·  bp_panther6_c", "en bp_panther6_c legacy tag mismatch: " + pLegEn);
                }
                // Check hdrInfantry layout & verify zero clipping on labels, AutoBurstInterval, and BotAmmo/AtAmmo ComboBox items
                CheckCardLayout(infantryCard, "MatchInfantryCard_lang" + li);
                foreach (Control ic in infantryCard.Controls) {
                    if (ic is Label && ic.Text != "?") {
                        if (ic.Width >= 200) {
                            Size measured = TextRenderer.MeasureText(ic.Text, ic.Font,
                                new Size(ic.Width, int.MaxValue), TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                            Assert(measured.Height <= ic.Height,
                                "Text clipped in hdrInfantry langIdx=" + li + " label=" + ic.Text.Substring(0, Math.Min(30, ic.Text.Length))
                                + " measuredH=" + measured.Height + " boxH=" + ic.Height);
                        } else if (ic.Width >= 100) {
                            Size measured = TextRenderer.MeasureText(ic.Text, ic.Font,
                                new Size(int.MaxValue, int.MaxValue), TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                            Assert(measured.Width <= ic.Width,
                                "Single-line label clipped in hdrInfantry langIdx=" + li + " text='" + ic.Text + "' measuredW=" + measured.Width + " boxW=" + ic.Width);
                        }
                    }
                }
                foreach (object itemObj in cAutoBurst.Items) {
                    string itemText = itemObj.ToString();
                    Size sz = TextRenderer.MeasureText(itemText, cAutoBurst.Font, new Size(int.MaxValue, int.MaxValue),
                        TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                    Assert(sz.Width <= burstComboUsableW,
                        "AutoBurstInterval ComboBox text clipped in langIdx=" + li + " text='" + itemText + "' measuredW=" + sz.Width + " usableW=" + burstComboUsableW);
                }
                foreach (ComboBox ammoCb in new[] { cBotAmmo, cAtAmmo }) {
                    foreach (object itemObj in ammoCb.Items) {
                        string itemText = itemObj.ToString();
                        Size sz = TextRenderer.MeasureText(itemText, ammoCb.Font, new Size(int.MaxValue, int.MaxValue),
                            TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(sz.Width <= comboUsableW,
                            "ComboBox text clipped in langIdx=" + li + " text='" + itemText + "' measuredW=" + sz.Width + " usableW=" + comboUsableW);
                    }
                }
                // Check timerCard layout & verify text fits cleanly inside labels, checkboxes, and timerHint
                CheckCardLayout(timerCard, "MatchTimerCard_lang" + li);
                foreach (Control tc in timerCard.Controls) {
                    if (tc is Label && tc.Text != "?") {
                        if (tc.Width >= 300) {
                            Size measured = TextRenderer.MeasureText(tc.Text, tc.Font,
                                new Size(tc.Width, int.MaxValue), TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix);
                            Assert(measured.Height <= tc.Height,
                                "Text clipped in hdrTimers langIdx=" + li + " label=" + tc.Text.Substring(0, Math.Min(30, tc.Text.Length))
                                + " measuredH=" + measured.Height + " boxH=" + tc.Height);
                        } else if (tc.Width >= 100) {
                            Size measured = TextRenderer.MeasureText(tc.Text, tc.Font,
                                new Size(int.MaxValue, int.MaxValue), TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                            Assert(measured.Width <= tc.Width,
                                "Single-line label clipped in hdrTimers langIdx=" + li + " text='" + tc.Text + "' measuredW=" + measured.Width + " boxW=" + tc.Width);
                        }
                    } else if (tc is CheckBox) {
                        Size measured = TextRenderer.MeasureText(tc.Text, tc.Font,
                            new Size(int.MaxValue, int.MaxValue), TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix);
                        Assert(measured.Width <= tc.Width - 22,
                            "CheckBox text clipped in hdrTimers langIdx=" + li + " text='" + tc.Text + "' measuredW=" + measured.Width + " usableW=" + (tc.Width - 22));
                    }
                }
            }
            Assert(seenLblOff.Count == 8, "Expected 8 distinct localized lblOffensive strings, got " + seenLblOff.Count);
            Assert(seenLblBotAmmo.Count == 8, "Expected 8 distinct localized lblBotAmmo strings, got " + seenLblBotAmmo.Count);
            Assert(seenBotAmmoItems.Count == 8, "Expected 8 distinct localized botAmmoItems strings, got " + seenBotAmmoItems.Count);
            Assert(seenLblBotFireRate.Count == 8, "Expected 8 distinct localized lblBotFireRate strings, got " + seenLblBotFireRate.Count);
            Assert(seenLblAutoBurst.Count == 8, "Expected 8 distinct localized lblAutoBurst strings, got " + seenLblAutoBurst.Count);
            Assert(seenAutoBurstItems.Count == 8, "Expected 8 distinct localized autoBurstItems strings, got " + seenAutoBurstItems.Count);
            Assert(seenBtnClearTanks.Count == 8, "Expected 8 distinct localized btnClearTanks strings, got " + seenBtnClearTanks.Count);
            Assert(seenCmdCleared.Count == 8, "Expected 8 distinct localized cmdCleared strings, got " + seenCmdCleared.Count);
            Assert(seenLblCmdMaxStrikes.Count == 8, "Expected 8 distinct localized lblCmdMaxStrikes strings, got " + seenLblCmdMaxStrikes.Count);
            Assert(seenLblOffFlankGRSec.Count == 8, "Expected 8 distinct localized lblOffFlankGRSec strings, got " + seenLblOffFlankGRSec.Count);
            Assert(seenLblMapInf.Count == 8, "Expected 8 distinct localized lblMapInf strings, got " + seenLblMapInf.Count);
            Assert(seenBtnMapAllOn.Count == 8, "Expected 8 distinct localized btnMapAllOn strings, got " + seenBtnMapAllOn.Count);
            Assert(seenBtnMapAllOff.Count == 8, "Expected 8 distinct localized btnMapAllOff strings, got " + seenBtnMapAllOff.Count);
            // Capture English Match, Armor, Player/MapIntel, Performance, & Spawner tab screenshots too
            langBox.SelectedIndex = 2; // English
            tabs.SelectedIndex = 0;
            Application.DoEvents();
            using (var b = new Bitmap(p.Width, p.Height)) {
                p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                b.Save(Path.Combine(shotDir, "panel_match_en.png"));
            }
            tabs.SelectedIndex = 1;
            Application.DoEvents();
            using (var b = new Bitmap(p.Width, p.Height)) {
                p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                b.Save(Path.Combine(shotDir, "panel_armor_en.png"));
            }
            tabs.SelectedIndex = 2;
            Application.DoEvents();
            using (var b = new Bitmap(p.Width, p.Height)) {
                p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                b.Save(Path.Combine(shotDir, "panel_player_en.png"));
            }
            tabs.SelectedIndex = 4;
            Application.DoEvents();
            using (var b = new Bitmap(p.Width, p.Height)) {
                p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                b.Save(Path.Combine(shotDir, "panel_perf_en.png"));
            }
            tabs.SelectedIndex = 5;
            mode.SelectedIndex = 3; // Rear GR
            Application.DoEvents();
            using (var b = new Bitmap(p.Width, p.Height)) {
                p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                b.Save(Path.Combine(shotDir, "panel_spawn_en.png"));
            }

            // Switch back to zh-CN for primary screenshots & INI roundtrip test
            langBox.SelectedIndex = 0;
            Application.DoEvents();

            // 4. Verify save() writes Difficulty + BotFireRate + AutoBurstInterval + BotHealth + BotAmmo + AtAmmo + timer + armor + CmdMaxStrikes + perf keys with exact defaults
            f.GetMethod("save", flags).Invoke(p, null);
            string iniDefault = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniDefault.Contains("Difficulty=140\r\nBotFireRate=100\r\nAutoBurstInterval=4\r\nBotHealth=100\r\nBotAmmo=1\r\nAtAmmo=1\r\nWarfare=0\r\nOffensive=0\r\nSkirmish=0\r\nCapture=0\r\nBotRespawn=5\r\nOffFlankGR=1\r\nOffFlankGRSec=300"),
                "solo.ini missing Difficulty/BotFireRate/AutoBurstInterval/BotHealth/BotAmmo/AtAmmo/timer/OffFlankGRSec defaults in expected order");
            Assert(iniDefault.Contains("ArmorBalance=1\r\nBalanceScore=6"), "solo.ini missing ArmorBalance=1 / BalanceScore=6 defaults");
            Assert(iniDefault.Contains("AiCmdFreq=100\r\nCmdMaxStrikes=5"), "solo.ini missing CmdMaxStrikes=5 default");
            Assert(iniDefault.Contains("TankIgnoreArmor=0"), "solo.ini missing TankIgnoreArmor=0");
            Assert(iniDefault.Contains("TankTier=0"), "solo.ini missing TankTier=0");
            Assert(iniDefault.Contains("TankRespawnSec=120"), "solo.ini missing TankRespawnSec=120");
            Assert(iniDefault.Contains("MaxTanksPerTeam=2"), "solo.ini missing MaxTanksPerTeam=2");
            Assert(iniDefault.Contains("MaxTanksGlobal=4"), "solo.ini missing MaxTanksGlobal=4");
            Assert(iniDefault.Contains("PerfScreenPct=100"), "solo.ini missing PerfScreenPct=100");
            Assert(iniDefault.Contains("PerfMapIconCull=1"), "solo.ini missing PerfMapIconCull=1");
            Assert(iniDefault.Contains("PerfFarMarkerCull=0"), "solo.ini missing PerfFarMarkerCull=0");
            Assert(iniDefault.Contains("MapEnemyInfantry=1\r\nMapEnemyVehicles=1\r\nMapEnemySpawns=1"),
                "solo.ini missing MapEnemyInfantry/MapEnemyVehicles/MapEnemySpawns defaults=1");
            Assert(!iniDefault.Contains("AxisAllMG42="), "solo.ini must NOT contain AxisAllMG42");

            // 4b. Verify Performance presets (Vanilla=0, Balanced=2, Extreme=5) & live label sync
            cPerfProfile.SelectedIndex = 5; // Extreme
            Application.DoEvents();
            Assert(cScreenPct.Value == 85 && screenPctBar.Value == 85 && screenPctValLbl.Text == "85%",
                "Extreme preset should set PerfScreenPct=85, got " + cScreenPct.Value + " / " + screenPctValLbl.Text);
            Assert(cMapIconCull.Checked == true && cFarMarkerCull.Checked == true,
                "Extreme preset should set PerfMapIconCull=1 and PerfFarMarkerCull=1");

            cPerfProfile.SelectedIndex = 0; // Vanilla
            Application.DoEvents();
            Assert(cScreenPct.Value == 100 && screenPctBar.Value == 100 && screenPctValLbl.Text.Contains("100%"),
                "Vanilla preset should restore PerfScreenPct=100");
            Assert(cMapIconCull.Checked == false && cFarMarkerCull.Checked == false,
                "Vanilla preset should set PerfMapIconCull=0 and PerfFarMarkerCull=0");

            cPerfProfile.SelectedIndex = 2; // Restore Balanced for clean screenshot
            Application.DoEvents();
            Assert(cScreenPct.Value == 100 && cMapIconCull.Checked == true && cFarMarkerCull.Checked == false,
                "Balanced preset values mismatch");

            // 5. Verify status, scoreboard, and ALL tabs render cleanly
            File.WriteAllText(Path.Combine(root, "status.txt"), "TEST-2|0|Ready|foy_warfare|23|24|2|17|125, 5313, 17|3|7|1");
            File.WriteAllText(Path.Combine(root, "score.tsv"), "0\tPLAYER\t4\t1\t40\n1\t[BOT] AXIS-02\t0\t2\t0\n");

            // Select Rear GR mode (index 3) before rendering Spawner tab so screenshot shows it clearly
            Assert(mode.Items.Count == 5, "Expected 5 spawn modes");
            for (int mi = 0; mi < 5; mi++) {
                mode.SelectedIndex = mi;
                Application.DoEvents();
                bool expectCoords = (mi == 4);
                Assert(xNum.Enabled == expectCoords && yNum.Enabled == expectCoords &&
                       zNum.Enabled == expectCoords && yawNum.Enabled == expectCoords,
                    "Coord controls enabled state wrong for spawn mode index=" + mi);
            }
            mode.SelectedIndex = 3; // Rear GR
            Application.DoEvents();

            for (int i = 0; i < tabs.TabCount; i++) {
                tabs.SelectedIndex = i;
                Application.DoEvents();
                tabs.SelectedTab.CreateControl();
                f.GetMethod("update", flags).Invoke(p, null);
                using (var b = new Bitmap(p.Width, p.Height)) {
                    p.DrawToBitmap(b, new Rectangle(0, 0, p.Width, p.Height));
                    b.Save(Path.Combine(shotDir, "panel" + i + ".png"));
                    if (i == 0) b.Save(Path.Combine(shotDir, "panel_match_zh.png"));
                    if (i == 1) b.Save(Path.Combine(shotDir, "panel_armor_zh.png"));
                    if (i == 2) b.Save(Path.Combine(shotDir, "panel_player_zh.png"));
                }
            }

            // 5b. Verify live in-match auto-save wiring for BotFireRate, Difficulty, BotHealth, BotAmmo, AtAmmo, Warfare, Offensive, Skirmish, Capture + HideToGame() manual typing flush
            tabs.SelectedIndex = 0;
            Application.DoEvents();
            var botCapSaveTimer = (System.Windows.Forms.Timer)f.GetField("botCapSaveTimer", flags).GetValue(p);
            var suppressField = f.GetField("suppressAutoSave", flags);
            var syncingPerfField = f.GetField("syncingPerf", flags);
            Assert(((string)f.GetField("session", flags).GetValue(p)) == "TEST-2", "Expected active session TEST-2 for live auto-save test");

            // BotFireRate TrackBar & NumericUpDown live auto-save + guards
            botCapSaveTimer.Stop();
            fireRateBar.Value = 175;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled && cBotFireRate.Value == 175,
                "Live auto-save timer did not arm on BotFireRate TrackBar change");
            botCapSaveTimer.Stop();

            cBotFireRate.Value = 250;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled && fireRateBar.Value == 250,
                "Live auto-save timer did not arm on BotFireRate NumericUpDown change");
            botCapSaveTimer.Stop();

            suppressField.SetValue(p, true);
            cBotFireRate.Value = 125;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "suppressAutoSave=true must prevent botCapSaveTimer from arming for BotFireRate");
            suppressField.SetValue(p, false);

            syncingPerfField.SetValue(p, true);
            cBotFireRate.Value = 100;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "syncingPerf=true must prevent botCapSaveTimer from arming for BotFireRate");
            syncingPerfField.SetValue(p, false);

            // AutoBurstInterval live auto-save + guards
            botCapSaveTimer.Stop();
            cAutoBurst.SelectedIndex = 0;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on AutoBurstInterval change");
            botCapSaveTimer.Stop();

            suppressField.SetValue(p, true);
            cAutoBurst.SelectedIndex = 7;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "suppressAutoSave=true must prevent botCapSaveTimer for AutoBurstInterval");
            suppressField.SetValue(p, false);

            syncingPerfField.SetValue(p, true);
            cAutoBurst.SelectedIndex = 4;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "syncingPerf=true must prevent botCapSaveTimer for AutoBurstInterval");
            syncingPerfField.SetValue(p, false);

            // ArmorBalance immediate live persistence, BalanceScore & CmdMaxStrikes live auto-save, and Delete All Tanks button
            tabs.SelectedIndex = 1;
            Application.DoEvents();
            Assert(btnClearTanks.Enabled, "btnClearTanks must be enabled once active match session connects");
            botCapSaveTimer.Stop();
            cArmorBalance.Checked = false;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "ArmorBalance toggle must save immediately (not leave debounce timer pending)");
            string iniArmorBalOff = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniArmorBalOff.Contains("ArmorBalance=0"), "ArmorBalance=0 did not flush immediately to solo.ini on toggle OFF");

            cArmorBalance.Checked = true;
            Application.DoEvents();
            string iniArmorBalOn = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniArmorBalOn.Contains("ArmorBalance=1"), "ArmorBalance=1 did not flush immediately to solo.ini on toggle ON");

            suppressField.SetValue(p, true);
            cArmorBalance.Checked = false;
            Application.DoEvents();
            Assert(File.ReadAllText(Path.Combine(root, "solo.ini")).Contains("ArmorBalance=1"),
                "suppressAutoSave=true must prevent ArmorBalance immediate save");
            cArmorBalance.Checked = true;
            suppressField.SetValue(p, false);

            botCapSaveTimer.Stop();
            cBalanceScore.Value = 9;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on BalanceScore change");
            botCapSaveTimer.Stop();

            cCmdMaxStrikes.Value = 50;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on CmdMaxStrikes=50 change");
            botCapSaveTimer.Stop();
            cCmdMaxStrikes.Value = 1;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on CmdMaxStrikes=1 change");
            botCapSaveTimer.Stop();

            // Click Delete All Tanks button -> emits clear_tanks command WITHOUT modifying TanksEnabled
            Assert(cTanksEnabled.Checked == true, "TanksEnabled should be true before clear_tanks click");
            btnClearTanks.PerformClick();
            Application.DoEvents();
            Assert(cTanksEnabled.Checked == true, "Clicking Delete All Tanks MUST NOT disable TanksEnabled");
            string cmdsClear = File.ReadAllText(Path.Combine(root, "commands.txt"));
            Assert(cmdsClear.Contains("TEST-2|") && cmdsClear.Contains("|clear_tanks\r\n"),
                "Delete All Tanks button did not emit clear_tanks command: " + cmdsClear);
            tabs.SelectedIndex = 0;
            Application.DoEvents();

            // Difficulty & BotHealth live auto-save verification
            botCapSaveTimer.Stop();
            cDifficulty.Value = 180;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm for Difficulty");
            botCapSaveTimer.Stop();
            syncingPerfField.SetValue(p, true);
            cDifficulty.Value = 140;
            syncingPerfField.SetValue(p, false);

            botCapSaveTimer.Stop();
            cBotHealth.Value = 120;
            Application.DoEvents();
            Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm for BotHealth");
            botCapSaveTimer.Stop();
            syncingPerfField.SetValue(p, true);
            cBotHealth.Value = 100;
            syncingPerfField.SetValue(p, false);

            foreach (string ammoKey in new[] { "BotAmmo", "AtAmmo" }) {
                var cb = (ComboBox)controls[ammoKey];
                botCapSaveTimer.Stop();
                cb.SelectedIndex = 0;
                Application.DoEvents();
                Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on SelectedIndexChanged for " + ammoKey);
                botCapSaveTimer.Stop();

                // Verify suppressAutoSave guard prevents arming
                suppressField.SetValue(p, true);
                cb.SelectedIndex = 2;
                Application.DoEvents();
                Assert(!botCapSaveTimer.Enabled, "suppressAutoSave=true must prevent botCapSaveTimer from arming for " + ammoKey);
                suppressField.SetValue(p, false);

                // Verify syncingPerf guard prevents arming (e.g. during language switch)
                syncingPerfField.SetValue(p, true);
                cb.SelectedIndex = 1;
                Application.DoEvents();
                Assert(!botCapSaveTimer.Enabled, "syncingPerf=true must prevent botCapSaveTimer from arming for " + ammoKey);
                syncingPerfField.SetValue(p, false);
            }

            string[] liveTimerKeys = { "Warfare", "Offensive", "Skirmish", "Capture", "OffFlankGRSec" };
            int[] liveTestVals = { 60, 20, 15, 45, 420 };
            for (int ti = 0; ti < liveTimerKeys.Length; ti++) {
                botCapSaveTimer.Stop();
                Assert(!botCapSaveTimer.Enabled, "botCapSaveTimer should be stopped before testing " + liveTimerKeys[ti]);
                ((NumericUpDown)controls[liveTimerKeys[ti]]).Value = liveTestVals[ti];
                Application.DoEvents();
                Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on ValueChanged for " + liveTimerKeys[ti]);
                botCapSaveTimer.Stop();
            }
            // Verify suppressAutoSave & syncingPerf guards prevent arming for Offensive and OffFlankGRSec
            suppressField.SetValue(p, true);
            cOffensive.Value = 10;
            cOffFlankGRSec.Value = 180;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "suppressAutoSave=true must prevent botCapSaveTimer from arming");
            suppressField.SetValue(p, false);
            syncingPerfField.SetValue(p, true);
            cOffFlankGRSec.Value = 300;
            Application.DoEvents();
            Assert(!botCapSaveTimer.Enabled, "syncingPerf=true must prevent botCapSaveTimer from arming for OffFlankGRSec");
            syncingPerfField.SetValue(p, false);

            // Verify HideToGame() commits manually typed digits in NumericUpDown and flushes pending save immediately
            cOffensive.Focus();
            Application.DoEvents();
            TextBox offEdit = null;
            foreach (Control child in cOffensive.Controls) {
                if (child is TextBox) { offEdit = (TextBox)child; break; }
            }
            Assert(offEdit != null, "Could not locate inner TextBox of Offensive NumericUpDown");
            botCapSaveTimer.Stop();
            offEdit.Text = "25"; // Simulate user typing "25" without pressing Enter or leaving control
            var curValField = typeof(NumericUpDown).GetField("currentValue", BindingFlags.NonPublic | BindingFlags.Instance);
            if (curValField != null) {
                Assert((decimal)curValField.GetValue(cOffensive) == 10m, "Backing currentValue should still be uncommitted 10 before HideToGame()");
            }
            Assert(!botCapSaveTimer.Enabled, "Timer should not be armed before HideToGame() commits typed text");
            f.GetMethod("HideToGame", flags).Invoke(p, null);
            if (curValField != null) {
                Assert((decimal)curValField.GetValue(cOffensive) == 25m, "HideToGame() failed to commit backing currentValue to 25");
            }
            Assert(!botCapSaveTimer.Enabled, "HideToGame() must stop & flush botCapSaveTimer");
            Assert(cOffensive.Value == 25, "HideToGame() failed to commit manually typed Offensive value 25, got " + cOffensive.Value);
            string iniAfterHide = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniAfterHide.Contains("Offensive=25"), "HideToGame() did not flush Offensive=25 to solo.ini");

            // 5c. Verify MapEnemyInfantry/Vehicles/Spawns live auto-save + One-Click All-Off / All-On immediate save
            tabs.SelectedIndex = 2;
            Application.DoEvents();
            foreach (string mapKey in new[] { "MapEnemyInfantry", "MapEnemyVehicles", "MapEnemySpawns" }) {
                var cb = (CheckBox)controls[mapKey];
                botCapSaveTimer.Stop();
                cb.Checked = false;
                Application.DoEvents();
                Assert(botCapSaveTimer.Enabled, "Live auto-save timer did not arm on CheckedChanged for " + mapKey);
                botCapSaveTimer.Stop();

                suppressField.SetValue(p, true);
                cb.Checked = true;
                Application.DoEvents();
                Assert(!botCapSaveTimer.Enabled, "suppressAutoSave=true must prevent botCapSaveTimer for " + mapKey);
                suppressField.SetValue(p, false);

                syncingPerfField.SetValue(p, true);
                cb.Checked = false;
                Application.DoEvents();
                Assert(!botCapSaveTimer.Enabled, "syncingPerf=true must prevent botCapSaveTimer for " + mapKey);
                syncingPerfField.SetValue(p, false);

                suppressField.SetValue(p, true);
                cb.Checked = true;
                suppressField.SetValue(p, false);
            }

            // Test One-Click Hide All Enemy from partial state (Inf=1, Veh=0, Spawns=1) -> all 3 off + immediate save
            suppressField.SetValue(p, true);
            cMapInf.Checked = true;
            cMapVeh.Checked = false;
            cMapSpawns.Checked = true;
            suppressField.SetValue(p, false);
            botCapSaveTimer.Stop();
            btnMapAllOff.PerformClick();
            Application.DoEvents();
            Assert(!cMapInf.Checked && !cMapVeh.Checked && !cMapSpawns.Checked,
                "btnMapAllOff must uncheck all 3 enemy map intel toggles");
            Assert(!botCapSaveTimer.Enabled, "btnMapAllOff should save immediately (not leave pending debounce timer)");
            string iniAllOff = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniAllOff.Contains("MapEnemyInfantry=0") && iniAllOff.Contains("MapEnemyVehicles=0") && iniAllOff.Contains("MapEnemySpawns=0"),
                "btnMapAllOff did not immediately persist all 3 enemy map intel toggles as 0 to solo.ini");

            // Test One-Click Show All Enemy from partial state (Inf=0, Veh=1, Spawns=0) -> all 3 on + immediate save
            suppressField.SetValue(p, true);
            cMapInf.Checked = false;
            cMapVeh.Checked = true;
            cMapSpawns.Checked = false;
            suppressField.SetValue(p, false);
            botCapSaveTimer.Stop();
            btnMapAllOn.PerformClick();
            Application.DoEvents();
            Assert(cMapInf.Checked && cMapVeh.Checked && cMapSpawns.Checked,
                "btnMapAllOn must check all 3 enemy map intel toggles");
            Assert(!botCapSaveTimer.Enabled, "btnMapAllOn should save immediately (not leave pending debounce timer)");
            string iniAllOn = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniAllOn.Contains("MapEnemyInfantry=1") && iniAllOn.Contains("MapEnemyVehicles=1") && iniAllOn.Contains("MapEnemySpawns=1"),
                "btnMapAllOn did not immediately persist all 3 enemy map intel toggles as 1 to solo.ini");

            // Restore timer values for subsequent round-trip test
            cWarfare.Value = 45;
            cOffensive.Value = 25;
            cSkirmish.Value = 15;
            cCapture.Value = 30;
            botCapSaveTimer.Stop();

            // 6. Verify reargr spawn command emission via actual spawn button click (if vehicles loaded) + direct send
            if (modelCb.Items.Count > 0) {
                tabs.SelectedIndex = 5;
                Application.DoEvents();
                sideCb.SelectedIndex = 1; // Enemy
                mode.SelectedIndex = 3;   // reargr
                Application.DoEvents();
                spawnBtn.PerformClick();
                string cmdsBtn = File.ReadAllText(Path.Combine(root, "commands.txt"));
                Assert(cmdsBtn.Contains("|spawn|") && cmdsBtn.Contains("|1|reargr|"),
                    "Spawn button with mode=3 did not emit reargr command: " + cmdsBtn);
            }
            f.GetMethod("send", flags).Invoke(p, new object[] { "spawn|bp_tiger_c|1|reargr|0|0|0|1|0" });
            var grid = (DataGridView)f.GetField("grid", flags).GetValue(p);
            string cmds = File.ReadAllText(Path.Combine(root, "commands.txt"));
            Assert(grid.Rows.Count == 2, "Scoreboard row count mismatch");
            Assert(cmds.Contains("TEST-2|") && cmds.Contains("spawn|bp_tiger_c|1|reargr|0|0|0|1|0"), "RearGR command missing");

            // 7. Verify non-default save & reload round-trip for BotFireRate, AutoBurstInterval, BotAmmo, AtAmmo, timers, armor, CmdMaxStrikes + perf controls
            cBotFireRate.Value = 225;
            cAutoBurst.SelectedIndex = 7;
            cBotAmmo.SelectedIndex = 2;
            cAtAmmo.SelectedIndex = 0;
            cIgnore.Checked = true;
            cTier.SelectedIndex = 5;
            cRespawn.Value = 240;
            cMaxTeam.Value = 3;
            cMaxGlobal.Value = 6;
            cArmorBalance.Checked = false;
            cBalanceScore.Value = 9;
            cCmdMaxStrikes.Value = 50;
            cOffFlankGR.Checked = false;
            cOffFlankGRSec.Value = 450;
            Assert(cOffFlankGRSec.Enabled == false, "OffFlankGRSec must remain disabled when OffFlankGR=false");
            cScreenPct.Value = 75;
            cMapIconCull.Checked = false;
            cFarMarkerCull.Checked = true;
            cMapInf.Checked = false;
            cMapVeh.Checked = true;
            cMapSpawns.Checked = false;
            Application.DoEvents();
            Assert(fireRateBar.Value == 225, "BotFireRate TrackBar did not sync to 225");
            Assert(cPerfProfile.SelectedIndex == 6, "Manual PerfScreenPct/checkbox edit must switch PerfProfile to Custom (6)");
            Assert(screenPctBar.Value == 75 && screenPctValLbl.Text == "75%", "PerfScreenPct TrackBar/label did not sync to 75%");
            f.GetMethod("save", flags).Invoke(p, null);
            string iniMod = File.ReadAllText(Path.Combine(root, "solo.ini"));
            Assert(iniMod.Contains("MapEnemyInfantry=0") && iniMod.Contains("MapEnemyVehicles=1") && iniMod.Contains("MapEnemySpawns=0"),
                "Modified MapEnemy* solo.ini values mismatch");
            Assert(iniMod.Contains("BotFireRate=225"), "Modified BotFireRate=225 missing from solo.ini");
            Assert(iniMod.Contains("AutoBurstInterval=7"), "Modified AutoBurstInterval=7 missing from solo.ini");
            Assert(iniMod.Contains("BotAmmo=2") && iniMod.Contains("AtAmmo=0"),
                "Modified BotAmmo/AtAmmo solo.ini values mismatch");
            Assert(iniMod.Contains("Warfare=45") && iniMod.Contains("Offensive=25") &&
                   iniMod.Contains("Skirmish=15") && iniMod.Contains("Capture=30") &&
                   iniMod.Contains("OffFlankGR=0") && iniMod.Contains("OffFlankGRSec=450"),
                "Modified timer / OffFlankGRSec solo.ini values mismatch");
            Assert(iniMod.Contains("TankIgnoreArmor=1") && iniMod.Contains("TankTier=5") &&
                   iniMod.Contains("TankRespawnSec=240") && iniMod.Contains("MaxTanksPerTeam=3") &&
                   iniMod.Contains("MaxTanksGlobal=6"), "Modified armor solo.ini values mismatch");
            Assert(iniMod.Contains("ArmorBalance=0") && iniMod.Contains("BalanceScore=9"),
                "Modified ArmorBalance/BalanceScore solo.ini values mismatch");
            Assert(iniMod.Contains("CmdMaxStrikes=50"), "Modified CmdMaxStrikes=50 missing from solo.ini");
            Assert(iniMod.Contains("PerfScreenPct=75") && iniMod.Contains("PerfMapIconCull=0") &&
                   iniMod.Contains("PerfFarMarkerCull=1"), "Modified perf solo.ini values mismatch");

            // 8. Verify UE4SS-settings.ini comment-preserving debug toggle round-trip (ON -> OFF -> ON)
            Assert(hookKeys.Length == 10, "Expected 10 verified UE4SS hook keys, got " + hookKeys.Length);
            chkUe4ssDebug.Checked = true;
            Application.DoEvents();
            string ueOn = File.ReadAllText(tempUe4ssIni);
            Assert(FieldPanel.ReadUe4ssDebugMode(tempUe4ssIni) == true, "ReadUe4ssDebugMode must be true after enabling");
            Assert(ueOn.Contains("; Whether to enable the external UE4SS debug console."), "UE4SS comment lost on enable");
            Assert(ueOn.Contains("; Engine hooks comment preserved"), "UE4SS hooks comment lost on enable");
            Assert(ueOn.Contains("GuiConsoleEnabled = 1 ; inline comment kept"), "Inline comment lost on enable");
            Assert(ueOn.Contains("GraphicsAPI = opengl") && ueOn.Contains("HookEngineTick = 1") &&
                   ueOn.Contains("HookLoadMap = 1") && ueOn.Contains("HookLocalPlayerExec = 1") &&
                   ueOn.Contains("HookProcessConsoleExec = 1") && ueOn.Contains("EngineTickResolveMethod = Scan") &&
                   ueOn.Contains("FExecVTableOffsetInLocalPlayer = 0x28"), "Unrelated or required-1 UE4SS keys altered on enable");
            foreach (string dk in debugKeys) Assert(ueOn.Contains(dk + " = 1"), "Missing enabled debug key: " + dk);
            foreach (string hk in hookKeys) {
                string expected = (hk == "HookBeginPlay" || hk == "HookEndPlay") ? (hk + "  = 1") : (hk + " = 1");
                Assert(ueOn.Contains(expected), "Missing enabled hook key (preserving spacing): " + expected);
            }

            chkUe4ssDebug.Checked = false;
            Application.DoEvents();
            string ueOff = File.ReadAllText(tempUe4ssIni);
            Assert(FieldPanel.ReadUe4ssDebugMode(tempUe4ssIni) == false, "ReadUe4ssDebugMode must be false after disabling");
            Assert(ueOff.Contains("; Whether to enable the external UE4SS debug console.") &&
                   ueOff.Contains("GuiConsoleEnabled = 0 ; inline comment kept") &&
                   ueOff.Contains("HookEngineTick = 1") && ueOff.Contains("HookLoadMap = 1") &&
                   ueOff.Contains("HookLocalPlayerExec = 1") && ueOff.Contains("HookProcessConsoleExec = 1"),
                "Comments or required-1 keys lost when disabling UE4SS debug");
            foreach (string dk in debugKeys) Assert(ueOff.Contains(dk + " = 0"), "Missing disabled debug key: " + dk);
            foreach (string hk in hookKeys) {
                string expected = (hk == "HookBeginPlay" || hk == "HookEndPlay") ? (hk + "  = 0") : (hk + " = 0");
                Assert(ueOff.Contains(expected), "Missing disabled hook key (preserving spacing): " + expected);
            }

            // Leave UE4SS debug enabled for fresh reload verification below
            chkUe4ssDebug.Checked = true;
            Application.DoEvents();
        }

        // Reload in a fresh FieldPanel instance to prove loadSettings() restores all infantry + armor + perf keys + UE4SS state
        using (Form p2 = (Form)Activator.CreateInstance(f, flags, null, new object[] { root }, null)) {
            var c2 = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(p2);
            var chkUe2 = (CheckBox)f.GetField("chkUe4ssDebug", flags).GetValue(p2);
            var fireRateBar2 = (TrackBar)f.GetField("fireRateBar", flags).GetValue(p2);
            var bar2 = (TrackBar)f.GetField("screenPctBar", flags).GetValue(p2);
            var lbl2 = (Label)f.GetField("screenPctValLbl", flags).GetValue(p2);
            Assert(((NumericUpDown)c2["BotFireRate"]).Value == 225 && fireRateBar2.Value == 225, "Reload BotFireRate=225 failed");
            Assert(((ComboBox)c2["AutoBurstInterval"]).SelectedIndex == 7, "Reload AutoBurstInterval=7 failed");
            Assert(((ComboBox)c2["BotAmmo"]).SelectedIndex == 2, "Reload BotAmmo failed");
            Assert(((ComboBox)c2["AtAmmo"]).SelectedIndex == 0, "Reload AtAmmo failed");
            Assert(((NumericUpDown)c2["Warfare"]).Value == 45, "Reload Warfare failed");
            Assert(((NumericUpDown)c2["Offensive"]).Value == 25, "Reload Offensive failed");
            Assert(((NumericUpDown)c2["Skirmish"]).Value == 15, "Reload Skirmish failed");
            Assert(((NumericUpDown)c2["Capture"]).Value == 30, "Reload Capture failed");
            Assert(((CheckBox)c2["OffFlankGR"]).Checked == false, "Reload OffFlankGR=0 failed");
            Assert(((NumericUpDown)c2["OffFlankGRSec"]).Value == 450, "Reload OffFlankGRSec=450 failed");
            Assert(((NumericUpDown)c2["OffFlankGRSec"]).Enabled == false, "Reload OffFlankGRSec.Enabled must sync to false when OffFlankGR=0");
            Assert(((CheckBox)c2["TankIgnoreArmor"]).Checked == true, "Reload TankIgnoreArmor failed");
            Assert(((ComboBox)c2["TankTier"]).SelectedIndex == 5, "Reload TankTier failed");
            Assert(((NumericUpDown)c2["TankRespawnSec"]).Value == 240, "Reload TankRespawnSec failed");
            Assert(((NumericUpDown)c2["MaxTanksPerTeam"]).Value == 3, "Reload MaxTanksPerTeam failed");
            Assert(((NumericUpDown)c2["MaxTanksGlobal"]).Value == 6, "Reload MaxTanksGlobal failed");
            Assert(((CheckBox)c2["ArmorBalance"]).Checked == false, "Reload ArmorBalance=0 failed");
            Assert(((NumericUpDown)c2["BalanceScore"]).Value == 9, "Reload BalanceScore=9 failed");
            Assert(((NumericUpDown)c2["CmdMaxStrikes"]).Value == 50, "Reload CmdMaxStrikes=50 failed");
            Assert(((NumericUpDown)c2["PerfScreenPct"]).Value == 75 && bar2.Value == 75 && lbl2.Text == "75%",
                "Reload PerfScreenPct failed");
            Assert(((CheckBox)c2["PerfMapIconCull"]).Checked == false, "Reload PerfMapIconCull failed");
            Assert(((CheckBox)c2["PerfFarMarkerCull"]).Checked == true, "Reload PerfFarMarkerCull failed");
            Assert(((CheckBox)c2["MapEnemyInfantry"]).Checked == false, "Reload MapEnemyInfantry=0 failed");
            Assert(((CheckBox)c2["MapEnemyVehicles"]).Checked == true, "Reload MapEnemyVehicles=1 failed");
            Assert(((CheckBox)c2["MapEnemySpawns"]).Checked == false, "Reload MapEnemySpawns=0 failed");
            Assert(chkUe2.Checked == true, "Reload chkUe4ssDebug state failed");
        }

        // Verify boundary + clamping round-trip for CmdMaxStrikes (1..50) and OffFlankGRSec (30..900)
        string clampLowDir = Path.Combine(root, "clamp_low");
        Directory.CreateDirectory(clampLowDir);
        File.WriteAllText(Path.Combine(clampLowDir, "solo.ini"), "[Solo]\r\nLang=en\r\nCmdMaxStrikes=1\r\nOffFlankGR=1\r\nOffFlankGRSec=30\r\n", new System.Text.UTF8Encoding(false));
        using (Form pLow = (Form)Activator.CreateInstance(f, flags, null, new object[] { clampLowDir }, null)) {
            var cLow = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(pLow);
            Assert(((NumericUpDown)cLow["CmdMaxStrikes"]).Value == 1, "Load CmdMaxStrikes=1 failed");
            Assert(((CheckBox)cLow["OffFlankGR"]).Checked == true, "Load OffFlankGR=1 failed");
            Assert(((NumericUpDown)cLow["OffFlankGRSec"]).Value == 30, "Load OffFlankGRSec=30 failed");
            Assert(((NumericUpDown)cLow["OffFlankGRSec"]).Enabled == true, "Load OffFlankGRSec.Enabled must be true when OffFlankGR=1");
            f.GetMethod("save", flags).Invoke(pLow, null);
            string iniLow = File.ReadAllText(Path.Combine(clampLowDir, "solo.ini"));
            Assert(iniLow.Contains("CmdMaxStrikes=1") && iniLow.Contains("OffFlankGRSec=30"), "Save CmdMaxStrikes=1 / OffFlankGRSec=30 failed");
        }

        string clampOobDir = Path.Combine(root, "clamp_oob");
        Directory.CreateDirectory(clampOobDir);
        File.WriteAllText(Path.Combine(clampOobDir, "solo.ini"), "[Solo]\r\nLang=en\r\nCmdMaxStrikes=999\r\nOffFlankGRSec=5\r\n", new System.Text.UTF8Encoding(false));
        using (Form pOob = (Form)Activator.CreateInstance(f, flags, null, new object[] { clampOobDir }, null)) {
            var cOob = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(pOob);
            Assert(((NumericUpDown)cOob["CmdMaxStrikes"]).Value == 50, "Clamp CmdMaxStrikes=999 -> 50 failed");
            Assert(((NumericUpDown)cOob["OffFlankGRSec"]).Value == 30, "Clamp OffFlankGRSec=5 -> 30 failed");
        }

        string clampHighDir = Path.Combine(root, "clamp_high");
        Directory.CreateDirectory(clampHighDir);
        File.WriteAllText(Path.Combine(clampHighDir, "solo.ini"), "[Solo]\r\nLang=en\r\nCmdMaxStrikes=0\r\nOffFlankGRSec=1500\r\n", new System.Text.UTF8Encoding(false));
        using (Form pHigh = (Form)Activator.CreateInstance(f, flags, null, new object[] { clampHighDir }, null)) {
            var cHigh = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(pHigh);
            Assert(((NumericUpDown)cHigh["CmdMaxStrikes"]).Value == 1, "Clamp CmdMaxStrikes=0 -> 1 failed");
            Assert(((NumericUpDown)cHigh["OffFlankGRSec"]).Value == 900, "Clamp OffFlankGRSec=1500 -> 900 failed");
        }

        // Verify legacy solo.ini (omitting MapEnemyInfantry, AutoBurstInterval, CmdMaxStrikes, OffFlankGR, OffFlankGRSec) falls back cleanly to defaults
        string legacyDir = Path.Combine(root, "legacy_upgrade");
        Directory.CreateDirectory(legacyDir);
        File.WriteAllText(Path.Combine(legacyDir, "solo.ini"), "[Solo]\r\nLang=zh-CN\r\nMapEnemyVehicles=0\r\nMapEnemySpawns=1\r\n", new System.Text.UTF8Encoding(false));
        using (Form pLegacy = (Form)Activator.CreateInstance(f, flags, null, new object[] { legacyDir }, null)) {
            var cLeg = (Dictionary<string, Control>)f.GetField("controls", flags).GetValue(pLegacy);
            Assert(((ComboBox)cLeg["AutoBurstInterval"]).SelectedIndex == 4, "Legacy solo.ini missing AutoBurstInterval must default to 4");
            Assert(((NumericUpDown)cLeg["CmdMaxStrikes"]).Value == 5, "Legacy solo.ini missing CmdMaxStrikes must default to 5");
            Assert(((CheckBox)cLeg["OffFlankGR"]).Checked == true, "Legacy solo.ini missing OffFlankGR must default to true (1)");
            Assert(((NumericUpDown)cLeg["OffFlankGRSec"]).Value == 300, "Legacy solo.ini missing OffFlankGRSec must default to 300");
            Assert(((NumericUpDown)cLeg["OffFlankGRSec"]).Enabled == true, "Legacy solo.ini missing OffFlankGR must leave OffFlankGRSec enabled");
            Assert(((CheckBox)cLeg["ArmorBalance"]).Checked == true, "Legacy solo.ini missing ArmorBalance must default to true (1)");
            Assert(((CheckBox)cLeg["MapEnemyInfantry"]).Checked == true, "Legacy solo.ini missing MapEnemyInfantry must default to true (1)");
            Assert(((CheckBox)cLeg["MapEnemyVehicles"]).Checked == false, "Legacy solo.ini MapEnemyVehicles=0 must load as false");
            Assert(((CheckBox)cLeg["MapEnemySpawns"]).Checked == true, "Legacy solo.ini MapEnemySpawns=1 must load as true");
        }

        Console.WriteLine("PASS: all R23 CmdMaxStrikes (1..50) + OffFlankGRSec (30..900, toggle enable/disable sync) + AutoBurstInterval + Delete All Tanks (clear_tanks) + ArmorBalance immediate persistence + MapEnemyInfantry + BotFireRate/BotAmmo/timer/armor/perf controls, 0-overlap/0-clip layout across all 7 tabs & 8 langs, INI + clamp + legacy default + UE4SS comment-preserving roundtrip (" +
            hookKeys.Length + " hook keys), all 7 tabs rendered");
    }
}
