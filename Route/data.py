import random

users = [f"user_{i}" for i in range(1, 51)]

def generate_line(user):
    # Rota boa
    if random.random() < 0.5:
        distancia = round(random.uniform(4.5, 6.0), 1)
        tempo = round(random.uniform(8, 12), 1)
        custo = round(random.uniform(2, 4), 1)
        label = 1
    # Rota ruim
    else:
        distancia = round(random.uniform(6.5, 8.0), 1)
        tempo = round(random.uniform(10, 15), 1)
        custo = round(random.uniform(10, 15), 1)
        label = 0
    return f"{distancia} {tempo} {custo} {label} {user}"

# Arquivo de treino
with open("train.txt", "w") as f:
    f.write("500 4\n")
    for _ in range(500):
        user = random.choice(users)
        f.write(generate_line(user) + "\n")

# Arquivo de teste
with open("test.txt", "w") as f:
    f.write("200 4\n")
    for _ in range(200):
        user = random.choice(users)
        f.write(generate_line(user) + "\n")
