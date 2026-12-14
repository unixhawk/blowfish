val ch = channel(1)
ch.close()
select([{ch: ch, send: 1}], 0)
