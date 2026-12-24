from tally.api import Counter

counter = Counter.create(41)
assert counter.next() == 42

print("Python counter passed")
