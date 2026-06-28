#include <GLFW\glfw3.h>
#include <cmath>
#include <stdlib.h>
#include <vector>
#include <time.h>

using namespace std;

const float DEG2RAD = 3.14159f / 180.0f;
const float SCREEN_LEFT = -1.0f;
const float SCREEN_RIGHT = 1.0f;
const float SCREEN_BOTTOM = -1.0f;
const float SCREEN_TOP = 1.0f;
const float STARTING_CIRCLE_SPEED = 0.03f;
const float MAX_CIRCLE_SPEED = 0.075f;
const float WALL_SPEED_BOOST = 1.04f;
const float BOTTOM_WALL_FRICTION = 0.90f;
const float MIN_SPLIT_RADIUS = 0.018f;
const size_t MAX_CIRCLES = 48;
const int BRICK_STARTING_DURABILITY = 3;

void processInput(GLFWwindow* window);
void DirectionToVelocity(int direction, float speed, float& velocityX, float& velocityY);

enum BRICKTYPE { REFLECTIVE, DESTRUCTABLE };
enum ONOFF { ON, OFF };

float ClampFloat(float value, float minimumValue, float maximumValue)
{
	if (value < minimumValue)
	{
		return minimumValue;
	}

	if (value > maximumValue)
	{
		return maximumValue;
	}

	return value;
}

float VectorLength(float x, float y)
{
	return sqrt((x * x) + (y * y));
}

void NormalizeVector(float& x, float& y, float fallbackX, float fallbackY)
{
	float length = VectorLength(x, y);
	if (length <= 0.0001f)
	{
		x = fallbackX;
		y = fallbackY;
		length = VectorLength(x, y);
	}

	if (length > 0.0001f)
	{
		x /= length;
		y /= length;
	}
}

int GetRandomDirection()
{
	return (rand() % 8) + 1;
}

int GetRandomDirectionAwayFromWall(float normalX, float normalY)
{
	for (int attempt = 0; attempt < 16; attempt++)
	{
		int randomDirection = GetRandomDirection();
		float testVelocityX;
		float testVelocityY;
		DirectionToVelocity(randomDirection, 1.0f, testVelocityX, testVelocityY);

		if ((testVelocityX * normalX) + (testVelocityY * normalY) > 0.1f)
		{
			return randomDirection;
		}
	}

	if (fabs(normalX) > fabs(normalY))
	{
		return normalX > 0.0f ? 2 : 4;
	}

	return normalY > 0.0f ? 3 : 1;
}

float RandomFloat(float minimumValue, float maximumValue)
{
	float randomPercent = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
	return minimumValue + ((maximumValue - minimumValue) * randomPercent);
}

void DirectionToVelocity(int direction, float speed, float& velocityX, float& velocityY)
{
	velocityX = 0.0f;
	velocityY = 0.0f;

	if (direction == 1 || direction == 5 || direction == 6)
	{
		velocityY -= 1.0f;
	}

	if (direction == 2 || direction == 5 || direction == 7)
	{
		velocityX += 1.0f;
	}

	if (direction == 3 || direction == 7 || direction == 8)
	{
		velocityY += 1.0f;
	}

	if (direction == 4 || direction == 6 || direction == 8)
	{
		velocityX -= 1.0f;
	}

	NormalizeVector(velocityX, velocityY, 1.0f, 0.0f);
	velocityX *= speed;
	velocityY *= speed;
}

class Brick
{
public:
	float red, green, blue;
	float baseRed, baseGreen, baseBlue;
	float x, y, width, height;
	BRICKTYPE brick_type;
	ONOFF onoff;
	int durability;
	int maxDurability;

	Brick(BRICKTYPE brickType, float xx, float yy, float brickWidth, float brickHeight, float rr, float gg, float bb)
	{
		brick_type = brickType;
		x = xx;
		y = yy;
		width = brickWidth;
		height = brickHeight;
		red = rr;
		green = gg;
		blue = bb;
		baseRed = rr;
		baseGreen = gg;
		baseBlue = bb;
		maxDurability = BRICK_STARTING_DURABILITY;
		durability = maxDurability;
		onoff = ON;
	}

	bool IsActive() const
	{
		return onoff == ON && durability > 0;
	}

	float Left() const
	{
		return x - (width / 2.0f);
	}

	float Right() const
	{
		return x + (width / 2.0f);
	}

	float Bottom() const
	{
		return y - (height / 2.0f);
	}

	float Top() const
	{
		return y + (height / 2.0f);
	}

	void UpdateDamageColor()
	{
		float damagePercent = 1.0f - (static_cast<float>(durability) / static_cast<float>(maxDurability));
		red = ClampFloat(baseRed + (damagePercent * 0.55f), 0.0f, 1.0f);
		green = ClampFloat(baseGreen * (1.0f - (damagePercent * 0.45f)), 0.0f, 1.0f);
		blue = ClampFloat(baseBlue * (1.0f - (damagePercent * 0.65f)), 0.0f, 1.0f);
	}

	void RegisterHit()
	{
		if (!IsActive())
		{
			return;
		}

		durability--;
		if (durability <= 0)
		{
			onoff = OFF;
			return;
		}

		UpdateDamageColor();
	}

	void drawBrick()
	{
		if (IsActive())
		{
			float halfWidth = width / 2.0f;
			float halfHeight = height / 2.0f;

			glColor3f(red, green, blue);
			glBegin(GL_POLYGON);

			glVertex2f(x + halfWidth, y + halfHeight);
			glVertex2f(x + halfWidth, y - halfHeight);
			glVertex2f(x - halfWidth, y - halfHeight);
			glVertex2f(x - halfWidth, y + halfHeight);

			glEnd();
		}
	}
};

class Circle
{
public:
	float red, green, blue;
	float radius;
	float x;
	float y;
	float speed;
	float velocityX;
	float velocityY;
	int direction; // 1=up 2=right 3=down 4=left 5=up right 6=up left 7=down right 8=down left
	bool hasHitWall;
	bool canSplit;

	Circle(float xx, float yy, float rad, int dir, float r, float g, float b, bool splitOnCollision)
	{
		x = xx;
		y = yy;
		radius = rad;
		red = r;
		green = g;
		blue = b;
		speed = STARTING_CIRCLE_SPEED;
		direction = dir;
		hasHitWall = false;
		canSplit = splitOnCollision;
		DirectionToVelocity(direction, speed, velocityX, velocityY);
	}

	float GetSpeed() const
	{
		return VectorLength(velocityX, velocityY);
	}

	void SetVelocity(float newVelocityX, float newVelocityY)
	{
		velocityX = newVelocityX;
		velocityY = newVelocityY;
		speed = GetSpeed();

		if (speed <= 0.0001f)
		{
			direction = GetRandomDirection();
			DirectionToVelocity(direction, STARTING_CIRCLE_SPEED, velocityX, velocityY);
			speed = STARTING_CIRCLE_SPEED;
		}
	}

	void SetSpeed(float newSpeed)
	{
		float unitX = velocityX;
		float unitY = velocityY;
		NormalizeVector(unitX, unitY, 1.0f, 0.0f);
		speed = ClampFloat(newSpeed, STARTING_CIRCLE_SPEED * 0.45f, MAX_CIRCLE_SPEED);
		velocityX = unitX * speed;
		velocityY = unitY * speed;
	}

	void ScaleSpeed(float scale)
	{
		SetSpeed(GetSpeed() * scale);
	}

	void ReflectAroundNormal(float normalX, float normalY)
	{
		NormalizeVector(normalX, normalY, 1.0f, 0.0f);
		float dotProduct = (velocityX * normalX) + (velocityY * normalY);

		if (dotProduct < 0.0f)
		{
			velocityX -= 2.0f * dotProduct * normalX;
			velocityY -= 2.0f * dotProduct * normalY;
			speed = GetSpeed();
		}
	}

	void MoveOneStep()
	{
		x += velocityX;
		y += velocityY;
		HandleWallCollision();
	}

	void HandleWallCollision()
	{
		bool bounced = false;
		bool touchedBottom = false;
		float normalX = 0.0f;
		float normalY = 0.0f;

		if (x - radius < SCREEN_LEFT)
		{
			x = SCREEN_LEFT + radius;
			normalX += 1.0f;
			bounced = true;
		}
		else if (x + radius > SCREEN_RIGHT)
		{
			x = SCREEN_RIGHT - radius;
			normalX -= 1.0f;
			bounced = true;
		}

		if (y - radius < SCREEN_BOTTOM)
		{
			y = SCREEN_BOTTOM + radius;
			normalY += 1.0f;
			bounced = true;
			touchedBottom = true;
		}
		else if (y + radius > SCREEN_TOP)
		{
			y = SCREEN_TOP - radius;
			normalY -= 1.0f;
			bounced = true;
		}

		if (bounced)
		{
			NormalizeVector(normalX, normalY, -velocityX, -velocityY);

			if (hasHitWall)
			{
				ReflectAroundNormal(normalX, normalY);
			}
			else
			{
				direction = GetRandomDirectionAwayFromWall(normalX, normalY);
				DirectionToVelocity(direction, GetSpeed(), velocityX, velocityY);
				hasHitWall = true;
			}

			if (touchedBottom)
			{
				ScaleSpeed(BOTTOM_WALL_FRICTION);
			}

			ScaleSpeed(WALL_SPEED_BOOST);
		}
	}

	void CheckCollision(Brick* brk)
	{
		if (brk == NULL || !brk->IsActive())
		{
			return;
		}

		float closestX = ClampFloat(x, brk->Left(), brk->Right());
		float closestY = ClampFloat(y, brk->Bottom(), brk->Top());
		float distanceX = x - closestX;
		float distanceY = y - closestY;
		float distanceSquared = (distanceX * distanceX) + (distanceY * distanceY);

		if (distanceSquared > radius * radius)
		{
			return;
		}

		float normalX = 0.0f;
		float normalY = 0.0f;

		if (distanceSquared <= 0.0001f)
		{
			float distanceToLeft = x - brk->Left();
			float distanceToRight = brk->Right() - x;
			float distanceToBottom = y - brk->Bottom();
			float distanceToTop = brk->Top() - y;
			float smallestDistance = distanceToLeft;
			normalX = -1.0f;
			normalY = 0.0f;

			if (distanceToRight < smallestDistance)
			{
				smallestDistance = distanceToRight;
				normalX = 1.0f;
				normalY = 0.0f;
			}

			if (distanceToBottom < smallestDistance)
			{
				smallestDistance = distanceToBottom;
				normalX = 0.0f;
				normalY = -1.0f;
			}

			if (distanceToTop < smallestDistance)
			{
				normalX = 0.0f;
				normalY = 1.0f;
			}

			x += normalX * (smallestDistance + radius);
			y += normalY * (smallestDistance + radius);
		}
		else
		{
			float distance = sqrt(distanceSquared);
			normalX = distanceX / distance;
			normalY = distanceY / distance;
			float overlap = radius - distance;
			x += normalX * overlap;
			y += normalY * overlap;
		}

		ReflectAroundNormal(normalX, normalY);
		brk->RegisterHit();
	}

	void DrawCircle()
	{
		glColor3f(red, green, blue);
		glBegin(GL_POLYGON);
		for (int i = 0; i < 360; i++)
		{
			float degInRad = i * DEG2RAD;
			glVertex2f((cos(degInRad) * radius) + x, (sin(degInRad) * radius) + y);
		}
		glEnd();
	}
};

vector<Circle> world;
vector<Circle> pendingSpawns;

void AddCircle(float x, float y, float radius, int direction, float red, float green, float blue, bool canSplit)
{
	if (world.size() >= MAX_CIRCLES)
	{
		return;
	}

	world.push_back(Circle(x, y, radius, direction, red, green, blue, canSplit));
}

void BuildBrickLayout(vector<Brick>& bricks)
{
	bricks.clear();
	bricks.reserve(39);

	const int rowCounts[] = { 3, 5, 7, 9, 7, 5, 3 };
	const float rowColors[][3] = {
		{ 0.95f, 0.20f, 0.18f },
		{ 0.98f, 0.55f, 0.16f },
		{ 0.98f, 0.86f, 0.22f },
		{ 0.20f, 0.78f, 0.34f },
		{ 0.18f, 0.60f, 0.95f },
		{ 0.42f, 0.34f, 0.92f },
		{ 0.90f, 0.30f, 0.78f }
	};

	for (int row = 0; row < 7; row++)
	{
		int brickCount = rowCounts[row];
		float brickWidth = brickCount >= 7 ? 0.155f : (brickCount == 5 ? 0.19f : 0.235f);
		float brickHeight = row == 3 ? 0.115f : 0.10f;
		float gap = 0.025f;
		float totalWidth = (brickCount * brickWidth) + ((brickCount - 1) * gap);
		float startX = -(totalWidth / 2.0f) + (brickWidth / 2.0f);
		float y = 0.68f - (row * 0.155f);

		for (int column = 0; column < brickCount; column++)
		{
			float x = startX + (column * (brickWidth + gap));
			BRICKTYPE brickType = ((row + column) % 3 == 0) ? REFLECTIVE : DESTRUCTABLE;
			bricks.push_back(Brick(
				brickType,
				x,
				y,
				brickWidth,
				brickHeight,
				rowColors[row][0],
				rowColors[row][1],
				rowColors[row][2]));
		}
	}
}

void SpawnSplitCircles(Circle& circle, float normalX, float normalY, vector<Circle>& spawnedCircles, size_t activeCircleCount)
{
	if (!circle.canSplit || circle.radius <= MIN_SPLIT_RADIUS * 1.5f)
	{
		return;
	}

	circle.canSplit = false;

	if (activeCircleCount + spawnedCircles.size() >= MAX_CIRCLES)
	{
		return;
	}

	float parentSpeed = ClampFloat(circle.GetSpeed(), STARTING_CIRCLE_SPEED * 0.75f, MAX_CIRCLE_SPEED);
	float baseX = circle.velocityX;
	float baseY = circle.velocityY;
	NormalizeVector(baseX, baseY, normalX, normalY);
	NormalizeVector(normalX, normalY, baseX, baseY);

	float perpendicularX = -normalY;
	float perpendicularY = normalX;
	float childRadius = ClampFloat(circle.radius * 0.55f, MIN_SPLIT_RADIUS, circle.radius * 0.70f);
	circle.radius = ClampFloat(circle.radius * 0.82f, childRadius, circle.radius);

	for (int branch = -1; branch <= 1; branch += 2)
	{
		if (activeCircleCount + spawnedCircles.size() >= MAX_CIRCLES)
		{
			return;
		}

		float sideX = normalX + (perpendicularX * static_cast<float>(branch) * 0.85f);
		float sideY = normalY + (perpendicularY * static_cast<float>(branch) * 0.85f);
		NormalizeVector(sideX, sideY, baseX, baseY);

		float childVelocityX = (circle.velocityX * 0.65f) + (sideX * parentSpeed * 0.75f);
		float childVelocityY = (circle.velocityY * 0.65f) + (sideY * parentSpeed * 0.75f);
		float childSpeed = ClampFloat(VectorLength(childVelocityX, childVelocityY), STARTING_CIRCLE_SPEED * 0.65f, MAX_CIRCLE_SPEED * 0.90f);
		NormalizeVector(childVelocityX, childVelocityY, sideX, sideY);
		childVelocityX *= childSpeed;
		childVelocityY *= childSpeed;

		float spawnX = circle.x + (sideX * (circle.radius + childRadius + 0.01f));
		float spawnY = circle.y + (sideY * (circle.radius + childRadius + 0.01f));
		spawnX = ClampFloat(spawnX, SCREEN_LEFT + childRadius, SCREEN_RIGHT - childRadius);
		spawnY = ClampFloat(spawnY, SCREEN_BOTTOM + childRadius, SCREEN_TOP - childRadius);

		float colorShift = static_cast<float>(branch) * 0.12f;
		Circle child(
			spawnX,
			spawnY,
			childRadius,
			GetRandomDirection(),
			ClampFloat(circle.red + colorShift, 0.10f, 1.0f),
			ClampFloat(circle.green - colorShift, 0.10f, 1.0f),
			ClampFloat(circle.blue + (0.08f * static_cast<float>(branch)), 0.10f, 1.0f),
			false);
		child.SetVelocity(childVelocityX, childVelocityY);
		spawnedCircles.push_back(child);
	}
}

void HandleCircleCollisions(vector<Circle>& circles, vector<Circle>& spawnedCircles)
{
	spawnedCircles.clear();
	size_t activeCircleCount = circles.size();

	for (size_t i = 0; i < activeCircleCount; i++)
	{
		for (size_t j = i + 1; j < activeCircleCount; j++)
		{
			float deltaX = circles[j].x - circles[i].x;
			float deltaY = circles[j].y - circles[i].y;
			float minimumDistance = circles[i].radius + circles[j].radius;
			float distanceSquared = (deltaX * deltaX) + (deltaY * deltaY);

			if (distanceSquared > minimumDistance * minimumDistance)
			{
				continue;
			}

			float distance = sqrt(distanceSquared);
			float normalX = deltaX;
			float normalY = deltaY;
			NormalizeVector(normalX, normalY, 1.0f, 0.0f);

			if (distance <= 0.0001f)
			{
				distance = 0.0f;
			}

			float overlap = minimumDistance - distance;
			if (overlap > 0.0f)
			{
				float separation = overlap / 2.0f;
				circles[i].x -= normalX * separation;
				circles[i].y -= normalY * separation;
				circles[j].x += normalX * separation;
				circles[j].y += normalY * separation;
			}

			float relativeVelocityX = circles[j].velocityX - circles[i].velocityX;
			float relativeVelocityY = circles[j].velocityY - circles[i].velocityY;
			float velocityAlongNormal = (relativeVelocityX * normalX) + (relativeVelocityY * normalY);

			if (velocityAlongNormal < 0.0f)
			{
				float impulse = -velocityAlongNormal;
				circles[i].SetVelocity(circles[i].velocityX - (impulse * normalX), circles[i].velocityY - (impulse * normalY));
				circles[j].SetVelocity(circles[j].velocityX + (impulse * normalX), circles[j].velocityY + (impulse * normalY));
			}

			SpawnSplitCircles(circles[i], -normalX, -normalY, spawnedCircles, activeCircleCount);
			SpawnSplitCircles(circles[j], normalX, normalY, spawnedCircles, activeCircleCount);
		}
	}

	size_t availableCircleSlots = MAX_CIRCLES > circles.size() ? MAX_CIRCLES - circles.size() : 0;
	size_t circlesToAdd = spawnedCircles.size() < availableCircleSlots ? spawnedCircles.size() : availableCircleSlots;
	for (size_t i = 0; i < circlesToAdd; i++)
	{
		circles.push_back(spawnedCircles[i]);
	}

	spawnedCircles.clear();
}

int main(void)
{
	srand(static_cast<unsigned int>(time(NULL)));

	if (!glfwInit())
	{
		exit(EXIT_FAILURE);
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
	GLFWwindow* window = glfwCreateWindow(480, 480, "8-2 Assignment", NULL, NULL);

	if (!window)
	{
		glfwTerminate();
		exit(EXIT_FAILURE);
	}

	glfwMakeContextCurrent(window);
	glfwSwapInterval(1);

	vector<Brick> bricks;
	BuildBrickLayout(bricks);

	world.reserve(MAX_CIRCLES);
	pendingSpawns.reserve(MAX_CIRCLES);
	AddCircle(-0.22f, -0.72f, 0.05f, 2, 0.95f, 0.38f, 0.22f, true);
	AddCircle(0.22f, -0.72f, 0.05f, 4, 0.22f, 0.72f, 0.95f, true);

	while (!glfwWindowShouldClose(window))
	{
		int width, height;
		glfwGetFramebufferSize(window, &width, &height);
		glViewport(0, 0, width, height);
		glClear(GL_COLOR_BUFFER_BIT);

		processInput(window);

		for (size_t i = 0; i < world.size(); i++)
		{
			world[i].MoveOneStep();
		}

		for (size_t i = 0; i < world.size(); i++)
		{
			for (size_t j = 0; j < bricks.size(); j++)
			{
				world[i].CheckCollision(&bricks[j]);
			}
		}

		HandleCircleCollisions(world, pendingSpawns);

		for (size_t i = 0; i < bricks.size(); i++)
		{
			bricks[i].drawBrick();
		}

		for (size_t i = 0; i < world.size(); i++)
		{
			world[i].DrawCircle();
		}

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}

void processInput(GLFWwindow* window)
{
	if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
	{
		glfwSetWindowShouldClose(window, true);
	}

	static bool wasSpacePressed = false;
	bool isSpacePressed = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
	if (isSpacePressed && !wasSpacePressed)
	{
		AddCircle(
			RandomFloat(-0.20f, 0.20f),
			RandomFloat(-0.82f, -0.65f),
			RandomFloat(0.04f, 0.055f),
			GetRandomDirection(),
			RandomFloat(0.25f, 1.0f),
			RandomFloat(0.25f, 1.0f),
			RandomFloat(0.25f, 1.0f),
			true);
	}

	wasSpacePressed = isSpacePressed;
}
