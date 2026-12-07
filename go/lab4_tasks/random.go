package lab4_tasks

// Генератор повторяет последовательность из common.h в C++.
type random struct {
	state uint64
}

func (random *random) next(limit int) int {
	random.state += 0x9e3779b97f4a7c15
	value := random.state
	value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9
	value = (value ^ (value >> 27)) * 0x94d049bb133111eb
	return int((value ^ (value >> 31)) % uint64(limit))
}
