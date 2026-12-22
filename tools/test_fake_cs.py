from fake_cs import ClockState


def test_query_returns_time_only():
    s = ClockState(375, 0)
    assert s.handle("JC") == ("<jC 375>", None)


def test_set_broadcasts():
    assert ClockState(0, 0).handle("JC 375 4") == (None, "<jC 375 4>")


def test_same_minute_dropped():
    s = ClockState(375, 4)
    assert s.handle("JC 375 0") == (None, None)
    assert s.rate == 4


def test_other_frames_ignored():
    assert ClockState(0, 0).handle("s") == (None, None)
