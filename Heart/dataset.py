import random

def generate_dataset(filename, num_samples, num_features, num_users):
    with open(filename, 'w') as f:
        f.write(f"{num_samples} {num_features + 2}\n")  # +2: class + user_id
        for i in range(num_samples):
            features = [round(random.uniform(0, 1), 3) for _ in range(num_features)]
            label = random.randint(0, 1)
            user = f"user{random.randint(1, num_users)}"
            line = " ".join(map(str, features)) + f" {label} {user}\n"
            f.write(line)

# Exemplo de uso:
generate_dataset("train_user.txt", num_samples=20000, num_features=10, num_users=50)
generate_dataset("test_user.txt", num_samples=5000, num_features=10, num_users=50)
