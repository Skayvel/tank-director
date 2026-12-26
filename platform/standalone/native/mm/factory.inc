        if (ret != NULL)
            *ret = 1;
        if (!localLaunch263())
            return NULL;
        const int revision263 = atoi(&name[13]);
        const LocalFactory::Step next263 = once263.ask(name);
        if (!logLine263(next263 == LocalFactory::First ? "request" :
                next263 == LocalFactory::Again ? "reuse" : "decline", revision263))
            return NULL;
        if (next263 == LocalFactory::Refuse)
            return NULL;
        if (next263 == LocalFactory::Again)
        {
            if (!gamedll_lib || !gamedll_qvi || gamedll_iface != once263.picked)
                return NULL;
            if (ret != NULL)
                *ret = 0;
            return gamedll_iface;
        }
