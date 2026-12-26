        if (ret != NULL)
            *ret = 1;
        // Keep one startup decision for the entire process. The engine
        // still needs its own game interface when the profile is declined.
        static const bool direct305 = localLaunch263();
        if (!direct305 && gamedll_lib && gamedll_qvi)
        {
            if (strcmp(name,"ServerGameDLL005"))return NULL;
            if (ret != NULL)*ret=0;
            return gamedll_iface;
        }
        if (direct305)
        {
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
        }
