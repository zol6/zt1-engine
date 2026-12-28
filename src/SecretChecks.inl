    if (std::getenv("ZT_SECRET_CHECKS")) {
      std::ofstream log(outDir + "/secret.txt");
      auto &rs = Research::get();
      auto *b = rs.branch(1);
      if (!b || b->categories.empty() || !rs.branch(0)) return 1;
      for (auto &cat:rs.branch(0)->categories) if(cat.nameId==Research::secretsId) return 12;
      log << b->name << " " << b->nameId << " " << b->categories.back().name << std::endl;
      if (b->categories.back().nameId != Research::secretsId || b->enabled.back()) return 2;
      for (auto &p : b->categories.back().programs)
        log << p.target << " " << p.name << " " << p.icon << " present " << (ItemCatalog::get().findName(p.target) != nullptr) << std::endl;
      std::fill(b->enabled.begin(), b->enabled.end(), false);
      b->enabled.back() = true;
      b->fundingLevel = 3;
      rs.pick(*b);
      g_hud->showPanel(15, "");
      g_hud->showTab(15, 4010);
      capture("secret-conservation");
      g_hud->showPanel(0, "");
      auto *p = rs.current(*b);
      if (!p) return 3;
      const int id = p->target;
      log << "picked " << id << std::endl;
      rs.advance(3, [](int, double) { return false; });
      if (p->progress != 0) return 4;
      auto pay = [](int i, double amount) { return g_sim.payTick(ZooSim::Research, i, amount); };
      double before = g_sim.cash();
      rs.advance(3, pay);
      const float progress = p->progress;
      log << "paid " << before - g_sim.cash() << " progress " << progress << std::endl;
      if (progress <= 0 || g_sim.cash() >= before) return 5;
      b->enabled.back() = false;
      rs.advance(3, pay);
      if (p->progress != progress || rs.current(*b)) return 6;
      b->enabled.back() = true;
      rs.pick(*b);
      // Write the old layout with a paid, unfinished secret and reload it.
      auto *old = rs.branch(0);
      old->categories.push_back(b->categories.back());
      old->enabled.push_back(true);
      old->currentCategory = int(old->categories.size()) - 1;
      old->currentProgram = b->currentProgram;
      b->categories.pop_back();
      b->enabled.pop_back();
      b->currentCategory = b->currentProgram = -1;
      const auto path = outDir + "/secret.zoo";
      if (!gameSave(path)) return 13;
      // Restore the live tree before loading, as loadTree caches it by filename.
      old->categories.pop_back();
      old->enabled.pop_back();
      rs.configureSecrets(true);
      if (!gameLoad(rm,path)) return 13;
      world = g_world;
      b = rs.branch(1);
      p = rs.current(*b);
      if (!p || p->target!=id || p->progress!=progress || !b->enabled.back()) return 14;
      log << "legacy progress migrated" << std::endl;
      if (!gameSave(path) || !gameLoad(rm, path)) return 7;
      world = g_world;
      b = rs.branch(1);
      p = rs.current(*b);
      if (!p || p->target != id || p->progress != progress || !b->enabled.back()) return 8;
      log << "progress restored" << std::endl;
      for (int i = 0; i < 20000 && rs.current(*b); ++i) {
        auto result = rs.advance(3, pay);
        for (auto *done : result.completed) {
          applyResearch(*done);
          log << "unlocked " << done->name << std::endl;
        }
      }
      if (!p->done || rs.current(*b)) return 9;
      if (!gameSave(path) || !gameLoad(rm, path)) return 10;
      world = g_world;
      for (auto &pr : rs.branch(1)->categories.back().programs)
        if (pr.done && !ItemCatalog::get().isAvailable(*ItemCatalog::get().findName(pr.target))) return 11;
      log << "unlocks restored" << std::endl;
      return 0;
    }
