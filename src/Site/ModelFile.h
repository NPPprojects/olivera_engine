#include <string>
#include <vector>

class ModelFile
{

public:
  ModelFile(std::string _path);

  std::vector<double> getPositions();

  std::vector<int> getCorners();

  std::vector<int> getStarts();

  std::string getUnit();

private:
  void readLine(const char* _line, const char* _end);

  void readPosition(const char* _line, const char* _end);

  void readFace(const char* _line, const char* _end);

  void readComment(const char* _line, const char* _end);

  double readNumber(const char* &_at, const char* _end);

  std::vector<double> positions; // x, y and z of every point, with Z up
  std::vector<int> corners;      // which point is at every corner, one face after the other
  std::vector<int> starts;       // where the corners of every face start, and where the last ones end
  std::string unit;
  bool isYUp;
};
