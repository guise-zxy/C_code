#define _CRT_SECURE_NO_WARNINGS
#include"Queue.h"

//1.初始化
void QueueInit(Queue* pq)
{
	assert(pq);
	pq->head = NULL;
	pq->tail = NULL;
	pq->size = 0;
}


//2.队尾插入 
void QueuePush(Queue* pq, QDataType x)
{
	assert(pq);
	//assert(pq->head);
	QNode* newnode = (QNode*)malloc(sizeof(QNode));          //创建要插入的值为 value 的节点node
	if (newnode == NULL)
	{
		printf("malloc failed!\n");
		return;
	}
	newnode->val = x;
	newnode->next = NULL;



	if (pq->head == NULL)                                 //此时“队列”没有一个元素，head和tail都为NULL，即head和tail都需要从NULL被修改为newnode
	{
		pq->head = pq->tail = newnode;
	}
	else                                                  //“队列”里元素，只用改变tail
	{
		pq->tail->next = newnode;
		pq->tail = newnode;
		
	}
	pq->size++;
}



//3.队头删除  注意：“队列”只能从队头出
void QueuePop(Queue* pq)
{
	assert(pq);
	//assert(pq->head);
	assert(pq->size != 0);
	/*pq->head = pq->head->next;*/

	/*为什么要分队列“只有一个节点”和“有多个节点"来处理？？？
	因为只有一个节点的时候，head和tail的指向都要更改，指向NULL,否则tail为野指针了！！！
	而 else 分支里的只会处理 head。 所以，为了处理这种情况，得单独拿出来处理。

	*/
	if (pq->head->next == NULL)                                         
	{
		free(pq->head);
		pq->head = pq->tail = NULL;
	}
	else
	{


		QNode* next = pq->head->next;     /*不能直接像69行那样写，这样的话就会造成“找不到要删的head节点，导致内存泄漏。一定要记得每删除一个“节点”时，记得free!”*/
		free(pq->head);
		pq->head = next;


	}
	
	pq->size--;
}


//	4.取队头元素
QDataType Queuefront(Queue * pq)
{
	assert(pq);
	assert(pq->head);
	return pq->head->val;
}

//5.取队尾元素
QDataType Queueback(Queue * pq)
{
	assert(pq);
	assert(pq->tail);
	return pq->tail->val;
}



//6. 获取队列中有效元素个数 
int QueueSize(Queue* pq)
{
	assert(pq);
	return pq->size;
}


//7. 检测队列是否为空，如果为空返回非零结果，如果非空返回0 
int QueueEmpty(Queue* pq)
{
	assert(pq);
	return pq->size == 0;
}


//8.销毁队列
void QueueDestroy(Queue* pq)
{
	assert(pq);
	assert(pq->head);

	QNode* next = pq->head->next, * cur = pq->head;
	while (cur)
	{
		next = cur->next;
		free(cur);
		cur = next;
	}

	
	pq->head = NULL;             //此时出了循环，head与tail节点都已经被释放，不用再单独free了！！！
	pq->tail = NULL;
	pq->size = 0;
}
