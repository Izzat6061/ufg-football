// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import org.json.JSONArray;
import org.json.JSONObject;
final class UFGModelParser {
  static UFGMobileModel parse(String json) throws Exception {
    JSONObject root = new JSONObject(json);
    UFGMobileModel m = new UFGMobileModel();
    m.kind = root.optString("kind", "boot");
    m.title = root.optString("title", "UFG Football 2027");
    m.epoch = root.optInt("epoch");
    m.section = root.optString("section");
    m.broadcastPhase = root.optInt("broadcastPhase");
    m.broadcastElapsed = root.optInt("broadcastElapsed");
    m.offsideReplay = root.optInt("offsideReplay");
    m.sentOffMs = root.optInt("sentOffMs", -1);
    m.sentOffName = root.optString("sentOffName");
    m.offsideName = root.optString("offsideName");
    m.offsideDist = (float) root.optDouble("offsideDist", 0);
    m.offsideReveal = (float) root.optDouble("offsideReveal", 0);
    m.celebrationWipeStart = root.optInt("celebrationWipeStart", 11017);
    m.scorerName = root.optString("scorerName");
    m.scorerClub = root.optString("scorerClub");
    m.scorerGoals = root.optInt("scorerGoals");
    m.scorerNumber = root.optInt("scorerNumber");
    m.scorerAccent = (int) root.optLong("scorerAccent", 0xff79d7faL);
    m.scorerOwnGoal = root.optBoolean("scorerOwnGoal");
    m.celebrationSkippable = root.optBoolean("celebrationSkippable");
    m.competitionScreen = root.optInt("competitionScreen");
    m.competitionLeague = root.optInt("competitionLeague");
    m.competitionUser = root.optInt("competitionUser");
    m.competitionDivision = root.optInt("competitionDivision");
    m.divisionLevel = root.optInt("divisionLevel", 1);
    m.divisionSwaps = root.optInt("divisionSwaps");
    m.partnerDivision = root.optString("partnerDivision");
    m.season = root.optInt("season", 1);
    m.competitionStage = root.optInt("competitionStage");
    m.nextFixture = root.optInt("nextFixture");
    m.nextHome = root.optInt("nextHome");
    m.nextAway = root.optInt("nextAway");
    m.nextRound = root.optInt("nextRound");
    m.nextImportance = root.optInt("nextImportance");
    m.competitionType = root.optString("competitionType", "league");
    m.competitionName = root.optString("competitionName");
    m.eventName = root.optString("eventName");
    m.eventStage = root.optString("eventStage");
    m.eventProgress = root.optString("eventProgress");
    m.eventGood = root.optBoolean("eventGood");
    m.pointsEarned = root.optInt("pointsEarned", -1);
    m.pointsBonus = root.optInt("pointsBonus");
    m.pointsTotal = root.optInt("pointsTotal");
    m.heroId = root.optInt("heroId");
    m.heroSide = root.optInt("heroSide");
    m.heroMs = root.optInt("heroMs");
    m.heroLength = root.optInt("heroLength");
    JSONArray goals = root.optJSONArray("goals");
    if (goals != null)
      for (int i = 0; i < goals.length(); i++) {
        JSONObject g = goals.getJSONObject(i);
        int added = g.optInt("added");
        m.goals.add(new String[] {"" + g.optInt("side"), g.optInt("minute") + (added > 0 ? "+" + added : "") + "'",
            g.optString("name"), g.optBoolean("own") ? "1" : ""});
      }
    org.json.JSONObject manager = root.optJSONObject("manager");
    if (manager != null) {
      String[] keys = {"points", "played", "w", "d", "l", "gf", "ga", "trophies", "streak"};
      m.manager = new int[keys.length];
      for (int i = 0; i < keys.length; i++) m.manager[i] = manager.optInt(keys[i]);
    }
    m.seasonComplete = root.optBoolean("seasonComplete");
    m.forfeitConfirm = root.optBoolean("forfeitConfirm");
    m.resultSaved = root.optBoolean("resultSaved", true);
    m.transition = root.optBoolean("transition");
    m.transitionElapsed = root.optInt("transitionElapsed");
    m.addedMinutes = root.optInt("addedMinutes");
    m.periodEnd = root.optInt("periodEnd");
    m.matchPhase = root.optInt("matchPhase");
    m.homeColor = 0xff000000 | root.optInt("homeColor", 0x2f6fd6);
    m.awayColor = 0xff000000 | root.optInt("awayColor", 0xd63a3a);
    m.careerLive = root.optInt("careerLive");
    JSONArray orders = root.optJSONArray("coachPlan");
    if (orders != null)
      for (int i = 0; i < 5; i++)
        m.coachPlan[i] = orders.optInt(i, 1);
    if (root.optJSONObject("coachCase") != null)
      m.coachCase = parseQuick(root.optJSONObject("coachCase"));
    JSONObject career = root.optJSONObject("career");
    if (career != null)
      parseCareer(career, m.career);
    JSONArray standings = root.optJSONArray("standings");
    if (standings != null)
      for (int i = 0; i < standings.length(); i++) {
        JSONObject r = standings.getJSONObject(i);
        m.standings.add(new int[] {r.optInt("team"), r.optInt("played"), r.optInt("w"),
            r.optInt("d"), r.optInt("l"), r.optInt("gf"), r.optInt("ga"), r.optInt("points")});
      }
    JSONArray fixtures = root.optJSONArray("fixtures");
    if (fixtures != null)
      for (int i = 0; i < fixtures.length(); i++) {
        JSONObject r = fixtures.getJSONObject(i);
        m.fixtures.add(new int[] {r.optInt("id"), r.optInt("round"), r.optInt("home"),
            r.optInt("away"), r.optInt("hg"), r.optInt("ag"), r.optInt("ph"), r.optInt("pa"),
            r.optBoolean("played") ? 1 : 0});
      }
    JSONArray seasons = root.optJSONArray("seasons");
    if (seasons != null)
      for (int i = 0; i < seasons.length(); i++) {
        JSONObject r = seasons.getJSONObject(i);
        m.seasons.add(new String[] {r.optString("season"), r.optString("position"),
            r.optString("points"), r.optString("played"), r.optString("gf"), r.optString("ga"),
            r.optString("outcome")});
      }
    m.notice = root.optString("notice");
    m.homeName = root.optString("homeName", "UFG");
    m.awayName = root.optString("awayName", "CPU");
    m.settings = root.optBoolean("mobileSettings");
    m.showAbout = root.optBoolean("showAbout");
    m.homeTitle = root.optString("homeTitle");
    m.awayTitle = root.optString("awayTitle");
    m.homeLogo = root.optString("homeLogo");
    m.awayLogo = root.optString("awayLogo");
    m.homeScore = root.optInt("homeScore");
    m.awayScore = root.optInt("awayScore");
    m.seconds = root.optInt("seconds");
    m.defending = root.optBoolean("defending");
    m.penHome = root.optInt("penHome");
    m.penAway = root.optInt("penAway");
    m.matchMessage = root.optString("matchMessage");
    m.offside = root.optBoolean("offside");
    m.training = root.optInt("training");
    m.trainingDrill = root.optBoolean("trainingDrill");
    m.clearance = root.optBoolean("clearance");
    m.introMs = root.optInt("introMs", UFGMobileModel.INTRO_MS);
    m.introOut = root.optInt("introOut", -1);
    JSONArray plan = root.optJSONArray("introPlan");
    if (plan != null && plan.length() == m.introPlan.length)
      for (int i = 0; i < plan.length(); i++)
        m.introPlan[i] = plan.getInt(i);
    m.matchImportance = root.optInt("matchImportance");
    m.actualMs = root.optInt("actualMs", m.introMs);
    m.trailerMs = root.optInt("trailerMs");
    m.trailerRuns = root.optBoolean("trailerRuns");
    JSONArray cuts = root.optJSONArray("trailerPlan"), stars = root.optJSONArray("trailerNames");
    if (cuts != null && cuts.length() >= UFGTrailerFilm.PLAN) {
      m.trailerPlan = new int[cuts.length()];
      for (int i = 0; i < m.trailerPlan.length; i++)
        m.trailerPlan[i] = cuts.optInt(i);
    }
    if (stars != null && stars.length() >= UFGTrailerFilm.NAMES) {
      m.trailerNames = new String[stars.length()];
      for (int i = 0; i < m.trailerNames.length; i++)
        m.trailerNames[i] = stars.optString(i);
    }
    JSONArray stats = root.optJSONArray("stats");
    if (stats != null)
      for (int i = 0; i < stats.length(); i++) {
        JSONObject row = stats.getJSONObject(i);
        m.stats.add(
            new String[] {row.optString("label"), row.optString("home"), row.optString("away")});
      }
    JSONArray teams = root.optJSONArray("teams");
    if (teams != null)
      for (int i = 0; i < teams.length(); i++) {
        JSONObject t = teams.getJSONObject(i);
        UFGMobileModel.Team team = new UFGMobileModel.Team(t.getInt("id"), t.getString("name"),
            t.optString("short"), t.optString("logo"), t.optString("league"));
        team.leagueID = t.optInt("leagueID");
        team.colour1 = (int) t.optLong("colour1", 0xff2f6fd6L);
        team.colour2 = (int) t.optLong("colour2", 0xffffffffL);
        team.rating = t.optInt("rating");
        m.teams.add(team);
      }
    JSONArray items = root.optJSONArray("items");
    if (items != null)
      for (int i = 0; i < items.length(); i++) {
        JSONObject t = items.getJSONObject(i);
        UFGMobileModel.Item item = new UFGMobileModel.Item();
        item.id = t.getString("id");
        item.type = t.optString("type", "button");
        item.label = t.optString("label");
        item.enabled = t.optBoolean("enabled", true);
        item.value = (float) t.optDouble("value", 0);
        item.text = t.optString("value");
        item.selected = t.optString("selected");
        JSONArray options = t.optJSONArray("options");
        if (options != null)
          for (int j = 0; j < options.length(); j++) {
            JSONObject option = options.getJSONObject(j);
            item.options.add(new String[] {option.getString("id"), option.optString("label")});
          }
        m.items.add(item);
      }
    JSONArray notes = root.optJSONArray("notes");
    if (notes != null)
      for (int i = 0; i < notes.length(); i++) m.notes.add(notes.getString(i));
    m.clubID = root.optInt("clubID");
    m.menuMusic = root.optBoolean("menuMusic");
    m.musicVolume = (float) root.optDouble("musicVolume", .5);
    m.liveLineup = root.optBoolean("liveLineup");
    m.substitutions = root.optInt("substitutions");
    m.playerName = root.optString("playerName");
    JSONArray roster = root.optJSONArray("roster");
    if (roster != null)
      for (int i = 0; i < roster.length(); i++) {
        JSONObject player = roster.getJSONObject(i);
        m.roster.add(new String[] {player.optString("name"), player.optString("role")});
        UFGMobileModel.PlayerCard card = new UFGMobileModel.PlayerCard();
        card.id = player.optInt("id");
        card.slot = player.optInt("slot", i);
        card.name = player.optString("name");
        card.role = player.optString("role");
        card.slotRole = player.optString("slotRole");
        card.age = player.optInt("age");
        card.height = (float) player.optDouble("height");
        card.weight = player.optInt("weight");
        JSONArray details = player.optJSONArray("detailStats");
        if (details != null)
          for (int j = 0; j < Math.min(6, details.length()); j++)
            card.detailStats[j] = details.optInt(j);
        card.avatar = player.optString("avatar");
        card.rating = player.optInt("rating");
        card.x = (float) player.optDouble("x", .5);
        card.y = (float) player.optDouble("y", .5);
        card.energy = (float) player.optDouble("energy", 1);
        card.clubID = player.optInt("clubID");
        card.clubCode = player.optString("clubCode");
        card.clubName = player.optString("clubName");
        card.clubLogo = player.optString("clubLogo");
        card.ratingSource = player.optString("ratingSource", "UFG");
        card.alternateRoles = player.optString("alternateRoles");
        card.active = player.optBoolean("active", i < 11);
        card.blocked = player.optBoolean("blocked");
        m.cards.add(card);
      }
    JSONArray tactics = root.optJSONArray("tactics");
    if (tactics != null)
      for (int i = 0; i < tactics.length(); i++) {
        JSONObject entry = tactics.getJSONObject(i);
        UFGMobileModel.Item item = new UFGMobileModel.Item();
        item.id = entry.getString("id");
        item.value = (float) entry.optDouble("value");
        m.tactics.add(item);
      }
    m.roomRole = root.optInt("roomRole");
    m.roomConnected = root.optBoolean("roomConnected");
    m.roomActive = root.optBoolean("roomActive");
    m.roomClub = root.optString("roomClub");
    m.roomPeer = root.optString("roomPeer");
    m.roomStatus = root.optString("roomStatus");
    m.roomAddress = root.optString("roomAddress");
    m.marketActive = root.optBoolean("marketActive");
    m.marketClub = root.optString("marketClub");
    m.transferBudget = root.optLong("transferBudget");
    m.wageBudget = root.optLong("wageBudget");
    JSONArray marketClubs = root.optJSONArray("marketClubs");
    if (marketClubs != null)
      for (int i = 0; i < marketClubs.length(); i++) {
        JSONObject t = marketClubs.getJSONObject(i);
        UFGMobileModel.Team c = new UFGMobileModel.Team(t.optInt("id"), t.optString("name"),
            t.optString("short"), t.optString("logo"), t.optString("league"));
        c.code = t.optString("code");
        c.leagueID = t.optInt("leagueID");
        c.playable = t.optBoolean("playable", true);
        m.marketClubs.add(c);
      }
    JSONArray market = root.optJSONArray("market");
    if (market != null)
      for (int i = 0; i < market.length(); i++) {
        JSONObject p = market.getJSONObject(i);
        UFGMobileModel.PlayerCard c = new UFGMobileModel.PlayerCard();
        c.id = p.getInt("id");
        c.name = p.optString("name");
        c.sourceID = p.optString("sourceID");
        c.model = p.optString("model");
        c.avatar = p.optString("avatar");
        c.role = p.optString("role");
        c.reason = p.optString("reason");
        c.rating = p.optInt("rating");
        c.age = p.optInt("age");
        c.price = p.optLong("price");
        c.owned = p.optBoolean("owned");
        c.canBuy = p.optBoolean("canBuy");
        c.slot = p.optInt("slot", -1);
        c.clubID = p.optInt("clubID");
        c.leagueID = p.optInt("leagueID");
        c.clubCode = p.optString("clubCode");
        c.clubName = p.optString("clubName");
        c.clubLogo = p.optString("clubLogo");
        c.alternateRoles = p.optString("alternateRoles");
        c.ratingSource = p.optString("ratingSource", "UFG");
        c.height = (float) p.optDouble("height");
        c.weight = p.optInt("weight");
        JSONArray detail = p.optJSONArray("detailStats");
        if (detail != null)
          for (int j = 0; j < Math.min(6, detail.length()); j++)
            c.detailStats[j] = detail.optInt(j);
        JSONArray values = p.optJSONArray("stats");
        if (values != null)
          for (int j = 0; j < Math.min(9, values.length()); j++) c.stats[j] = values.optInt(j);
        m.market.add(c);
      }
    m.purchaseEvent = root.optLong("purchaseEvent");
    m.purchasedPlayer = root.optInt("purchasedPlayer");
    intro(root.optJSONArray("introHome"), m.introHome);
    intro(root.optJSONArray("introAway"), m.introAway);
    return m;
  }
  private static void intro(JSONArray a, java.util.List<UFGMobileModel.PlayerCard> out)
      throws Exception {
    if (a == null)
      return;
    for (int i = 0; i < Math.min(11, a.length()); i++) {
      JSONObject p = a.getJSONObject(i);
      UFGMobileModel.PlayerCard c = new UFGMobileModel.PlayerCard();
      c.id = p.getInt("id");
      c.slot = p.optInt("slot", i);
      c.name = p.optString("name");
      c.role = p.optString("role");
      c.slotRole = p.optString("slotRole");
      c.avatar = p.optString("avatar");
      c.rating = p.optInt("rating");
      c.clubID = p.optInt("clubID");
      c.clubLogo = p.optString("clubLogo");
      c.clubName = p.optString("clubName");
      c.ratingSource = p.optString("ratingSource", "UFG");
      c.x = (float) p.optDouble("x", .5);
      c.y = (float) p.optDouble("y", .5);
      c.energy = 1;
      c.active = true;
      out.add(c);
    }
  }
  private static void parseCareer(JSONObject c, UFGMobileModel.Career k) throws org.json.JSONException {
    k.mode = c.optInt("mode");
    k.club = c.optInt("club");
    k.clubName = c.optString("clubName");
    k.league = c.optString("league");
    k.season = c.optInt("season", 1);
    k.day = c.optInt("day", 1);
    k.daysToMatch = c.optInt("daysToMatch");
    k.energy = c.optInt("energy");
    k.morale = c.optInt("morale");
    k.trust = c.optInt("trust");
    k.sessions = c.optInt("sessions");
    k.maxSessions = c.optInt("maxSessions", 2);
    k.name = c.optString("name");
    k.role = c.optString("role", "CF");
    k.overall = c.optInt("overall");
    k.age = c.optInt("age");
    k.goals = c.optInt("goals");
    k.assists = c.optInt("assists");
    k.apps = c.optInt("apps");
    k.avg = c.optString("avg", "—");
    k.seasonGoals = c.optInt("seasonGoals");
    k.seasonAssists = c.optInt("seasonAssists");
    k.seasonApps = c.optInt("seasonApps");
    k.goalTarget = c.optInt("goalTarget");
    k.appsTarget = c.optInt("appsTarget");
    k.salary = c.optLong("salary");
    k.value = c.optLong("value");
    k.contract = c.optInt("contract");
    k.lastRating = c.optInt("lastRating");
    k.formation = c.optInt("formation");
    k.mentality = c.optInt("mentality", 1);
    k.pressing = c.optInt("pressing", 1);
    k.tempo = c.optInt("tempo", 1);
    k.width = c.optInt("width", 1);
    k.focus = c.optInt("focus");
    k.sharpness = c.optInt("sharpness");
    k.fitness = c.optInt("fitness");
    k.wins = c.optInt("wins");
    k.draws = c.optInt("draws");
    k.losses = c.optInt("losses");
    k.placeTarget = c.optInt("placeTarget");
    k.place = c.optInt("place");
    k.clubs = c.optInt("clubs");
    k.seasonComplete = c.optBoolean("seasonComplete");
    k.talk = c.optInt("talk", -1);
    k.sacked = c.optInt("sacked");
    k.trophies = c.optInt("trophies");
    k.injury = c.optInt("injury");
    k.budget = c.optLong("budget");
    k.eventTitle = c.optString("eventTitle");
    k.eventText = c.optString("eventText");
    k.scoutForm = c.optString("scoutForm");
    k.scoutStar = c.optString("scoutStar");
    k.scoutPlace = c.optInt("scoutPlace");
    k.scoutRating = c.optInt("scoutRating");
    k.clubRating = c.optInt("clubRating");
    JSONArray choices = c.optJSONArray("eventChoices");
    if (choices != null)
      for (int i = 0; i < choices.length(); i++)
        k.eventChoices.add(choices.optString(i));
    k.nextHome = c.optInt("nextHome");
    k.nextAway = c.optInt("nextAway");
    k.nextRound = c.optInt("nextRound");
    JSONArray attr = c.optJSONArray("attr"), xp = c.optJSONArray("xp");
    for (int i = 0; i < 6; i++) {
      k.attr[i] = attr != null ? attr.optInt(i) : 0;
      k.xp[i] = xp != null ? xp.optInt(i) : 0;
    }
    JSONArray table = c.optJSONArray("table");
    if (table != null)
      for (int i = 0; i < table.length(); i++) {
        JSONObject r = table.getJSONObject(i);
        k.table.add(new int[] {r.optInt("team"), r.optInt("played"), r.optInt("w"), r.optInt("d"),
            r.optInt("l"), r.optInt("gf"), r.optInt("ga"), r.optInt("points")});
      }
    JSONArray fixtures = c.optJSONArray("fixtures");
    if (fixtures != null)
      for (int i = 0; i < fixtures.length(); i++) {
        JSONObject r = fixtures.getJSONObject(i);
        k.fixtures.add(new int[] {r.optInt("round"), r.optInt("home"), r.optInt("away"),
            r.optInt("hg"), r.optInt("ag"), r.optBoolean("played") ? 1 : 0});
      }
    JSONArray news = c.optJSONArray("news");
    if (news != null)
      for (int i = 0; i < news.length(); i++) {
        JSONObject r = news.getJSONObject(i);
        int ago = Math.max(0, k.day - r.optInt("day"));
        k.news.add((ago == 0 ? "Сегодня" : ago == 1 ? "Вчера" : ago + " дн. назад") + " — "
            + r.optString("text"));
      }
    JSONArray offers = c.optJSONArray("offers");
    if (offers != null)
      for (int i = 0; i < offers.length(); i++) {
        JSONObject r = offers.getJSONObject(i);
        k.offers.add(new String[] {"" + r.optInt("club"), r.optString("name"),
            "" + r.optLong("salary"), "" + r.optInt("years"), "" + r.optInt("expires")});
      }
    JSONArray squad = c.optJSONArray("squad");
    if (squad != null)
      for (int i = 0; i < squad.length(); i++) {
        JSONObject r = squad.getJSONObject(i);
        k.squad.add(new String[] {r.optString("name"), r.optString("role"), "" + r.optInt("rating"),
            r.optBoolean("starter") ? "1" : "0", "" + r.optInt("id"), "" + r.optInt("energy", 100),
            r.optString("slot"), r.optBoolean("misplaced") ? "1" : "0"});
      }
    // 2027.61
    k.team = c.optInt("team");
    k.fans = c.optInt("fans");
    k.status = c.optInt("status", 2);
    k.statusName = c.optString("statusName");
    k.statusHint = c.optString("statusHint");
    k.task = c.optString("task");
    k.caps = c.optInt("caps");
    k.number = c.optInt("number");
    k.captain = c.optInt("captain") == 1;
    k.money = c.optLong("money");
    k.perkPoints = c.optInt("perkPoints");
    k.mark = c.optInt("mark") == 1;
    k.mood = c.optString("mood");
    k.prepAttack = c.optInt("prepAttack");
    k.prepDefence = c.optInt("prepDefence");
    k.stamina = c.optInt("stamina");
    k.setPieces = c.optInt("setPieces");
    k.office = c.optInt("office");
    k.samePlan = c.optInt("samePlan");
    k.coachAvg = c.optInt("coachAvg");
    JSONArray risk = c.optJSONArray("risk"), known = c.optJSONArray("known");
    for (int i = 0; i < 3 && risk != null; i++)
      k.risk[i] = risk.optInt(i);
    for (int i = 0; i < 5 && known != null; i++)
      k.known[i] = known.optInt(i);
    rows(c.optJSONArray("perks"), k.perks, "n", "w", "on");
    rows(c.optJSONArray("staff"), k.staff, "n", "w", "level", "fee", "next");
    rows(c.optJSONArray("skills"), k.skills, "n", "w", "level", "xp");
    JSONArray offices = c.optJSONArray("offices");
    for (int i = 0; offices != null && i < offices.length(); i++)
      k.offices.add(new String[] {offices.getJSONArray(i).optString(0), offices.getJSONArray(i).optString(1)});
    JSONObject rival = c.optJSONObject("rival");
    if (rival != null) {
      k.rivalClue = rival.optString("clue");
      k.rivalStudied = rival.optBoolean("studied");
      k.rivalStyle = rival.optString("style");
      k.rivalFormation = rival.optString("formation");
      k.rivalDanger = rival.optString("danger");
      k.rivalWeak = rival.optString("weak");
      k.rivalStar = rival.optString("star");
      k.rivalStarRating = rival.optInt("starRating");
    }
    if (c.optJSONObject("quick") != null)
      k.quick = parseQuick(c.optJSONObject("quick"));
    JSONObject report = c.optJSONObject("report");
    k.reportOpen = c.optInt("reportOpen") == 1;
    if (report != null) {
      UFGMobileModel.Report r = k.report = new UFGMobileModel.Report();
      r.home = report.optInt("home");
      r.away = report.optInt("away");
      r.homeGoals = report.optInt("hg");
      r.awayGoals = report.optInt("ag");
      r.rating = report.optInt("rating");
      r.mark = report.optString("mark", "—");
      r.note = report.optString("note");
      rows(report.optJSONArray("factors"), r.factors, "v", "n", "w");
      rows(report.optJSONArray("changes"), r.changes, "n", "a", "b");
    }
  }
  /** Objects of an array as rows of strings, in the order of the keys (true is "1"). */
  private static void rows(JSONArray from, java.util.List<String[]> to, String... keys)
      throws org.json.JSONException {
    for (int i = 0; from != null && i < from.length(); i++) {
      JSONObject r = from.getJSONObject(i);
      String[] row = new String[keys.length];
      for (int k = 0; k < keys.length; k++) {
        Object value = r.opt(keys[k]);
        row[k] = value == null ? "" : value instanceof Boolean ? ((Boolean) value ? "1" : "0") : value.toString();
      }
      to.add(row);
    }
  }
  private static UFGMobileModel.Quick parseQuick(JSONObject o) throws org.json.JSONException {
    UFGMobileModel.Quick q = new UFGMobileModel.Quick();
    q.mode = o.optInt("mode");
    q.minute = o.optInt("minute");
    q.home = o.optInt("home");
    q.away = o.optInt("away");
    q.homeGoals = o.optInt("hg");
    q.awayGoals = o.optInt("ag");
    q.finished = o.optBoolean("finished");
    q.title = o.optString("title");
    q.text = o.optString("text");
    JSONArray choices = o.optJSONArray("choices"), hints = o.optJSONArray("hints");
    for (int i = 0; choices != null && i < choices.length(); i++)
      q.choices.add(choices.optString(i));
    for (int i = 0; hints != null && i < hints.length(); i++)
      q.hints.add(hints.optString(i));
    rows(o.optJSONArray("feed"), q.feed, "m", "k", "t");
    return q;
  }
}
