/*
Functions Required
1.StockIn();
2.StockOut();
3.StockMove();
4.DisplayStock();
5.UndoLastStock();
6.DisplayStockMovementHistory();
0.Exit to Main Menu

The Above Functions has to be completed only by Stack using Linkedlist and MySQl.
- You have to make your own Sql Table in database/inventory.sql folder (IT SHOULD NOT EFFECT THE EXISTING CODE).
- Entering your Menu Should fetch everything from the database and store it locally.
- Stock in, Stock Out, Stock Move, Undo Last Stock should happen in both Locally stored data and in mysql so that while we call.
for displaying the movement history or the display stock it will not fetch data from database and insted fetch it locally.
- For Displaying make sure that it looks like tabular format (Refer the product.c)
- Exiting your menu should free up the data stored locally but make sure it should not effect the database.
- Other than the above mentioned Functions if you want to create any other function for supporting those functions you can.
- Make sure to use WriteLog, readline, clearinput functions from the MainManagement.
- Add Comments above each function mentioning what does that particular function does and why it was important.

- For any Code refrence refer Product.c file and make sure to uncomment you function from main.c

IMPORTANT NOTE: DO NOT REMOVE THESE COMMENTS!!!
*/